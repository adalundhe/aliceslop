#include "Game/Characters/Nell/StrandMotion.hpp"
#include "tests/AnchorControls.hpp"
#include "Game/Characters/Nell/TempleMotion.hpp"
#include "Game/Characters/Garments/Drape.hpp"
#include "Game/Characters/Nell/Crown.hpp"
#include "Game/Characters/Nell/StrandHistory.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include <array>
#include <cassert>
#include <cstdio>

using namespace orra;
namespace {
template <class Try> void rejects( Try test ) {
	try {
		test();
	} catch ( const std::invalid_argument& ) {
		return;
	}
	throw std::runtime_error( "Missing strand data accepted" );
}
struct Fixture {
	std::array<M4, 18> bones;
	StrandMotion::Mount pose;
	Fixture() : pose{ matrix_identity_float4x4, bones, {}, 0 } { bones.fill( matrix_identity_float4x4 ); }
};
constexpr auto calm = []( V3 ) { return V3{}; };
void single() {
	// A small unrelated hanging tuft. Slide a rounded support into it
	// and withdraw. There are no numbered hero bones or assumed heights.
	auto g = std::make_shared<StrandStudy>();
	g->material = { 1, .9f, 1, 1 };
	g->gravity = { 0, 0, -981 };
	g->curves.push_back( { 0, 10, 2, 0, 1, 0 } );
	for ( int i = 0; i < 10; ++i )
		g->samples.push_back( { { 0, 0, -float( i ) }, .004f } );
	g->contacts.push_back( { 0, { 1.22f, 0, -5 }, { 1, 1, 1 } } );
	StrandMotion m;
	Fixture f;
	m.attach( g, f.pose );
	for ( int i = 0; i < 30; ++i )
		m.step( f.pose, {}, calm );
	assert( simd_length( m.station( 5 ) - g->samples[5].calm ) < .0001f );
	float overlap = 0;
	for ( int i = 0; i < 60; ++i ) {
		f.bones[0].columns[3].x = -.52f * ( i + 1.f ) / 60.f;
		m.step( f.pose, {}, calm );
		const auto centre = g->contacts[0].centre + f.bones[0].columns[3].xyz;
		overlap = std::max( overlap, 1.f - simd_distance( centre, m.station( 5 ) ) );
	}
	printf( "Moving support min clearance %.4f cm relative to hull, shift %.3f cm\n", -overlap,
			m.station( 5 ).x );
	assert( overlap < .01f && m.station( 5 ).x < -.28f );
	for ( int i = 0; i < 240; ++i ) {
		f.bones[0].columns[3].x = std::min( 0.f, f.bones[0].columns[3].x + .01f );
		m.step( f.pose, {}, calm );
	}
	assert( simd_distance( m.station( 5 ), g->samples[5].calm ) < .01f );
	auto bad = *g;
	bad.curves[0].pin = 0;
	rejects( [&] { bad.validate(); } );
	bad = *g;
	bad.samples[5].calm = bad.samples[6].calm;
	rejects( [&] { bad.validate(); } );
	bad = *g;
	bad.contacts[0].radii.x = 0;
	rejects( [&] { bad.validate(); } );
	rejects( [&] { m.step( f.pose, { { NAN, 0, 0 }, 0 }, calm ); } );
	auto mount = f.pose;
	mount.bones = {};
	rejects( [&] { m.step( mount, {}, calm ); } );
	rejects( [&] { m.attach( nullptr, f.pose ); } );
	rejects( [] { interiorGuide( guideKey( 1 ), guideKey( 3 ), 1 ); } );
	assert( interiorGuide( 0, guideKey( 2 ), 2 ) == guideKey( 1 ) + 2 );
	assert( interiorGuide( guideKey( 3 ), 0, 3 ) == guideKey( 3 ) + 3 );
	assert( interiorGuide( 0, 0, 1 ) == 0 );
}

// A 2.2 mm support can pass midway between two 1 cm links.
// Test a centred end, an interior crossing, the opposite direction,
// a sweep over the complete diameter and a spatially separate control.
void linkContact() {
	auto run = []( float z, float side, float y, int ticks, float travel ) {
		auto g = std::make_shared<StrandStudy>();
		g->material = { 1, .9f, 1, 1 };
		g->gravity = { 0, 0, -981 };
		g->curves.push_back( { 0, 10, 2, 0, 1, 0 } );
		for ( int i = 0; i < 10; ++i )
			g->samples.push_back( { { 0, 0, -float( i ) }, .004f } );
		g->contacts.push_back( { 0, { side * .85f, y, z }, { .22f, .22f, .22f } } );
		Fixture f;
		StrandMotion m;
		m.attach( g, f.pose );
		float clearance = 10.f;
		for ( int i = 0; i < ticks; ++i ) {
			f.bones[0].columns[3].x = -side * travel * ( i + 1.f ) / ticks;
			m.step( f.pose, {}, calm );
			const V3 centre = g->contacts[0].centre + f.bones[0].columns[3].xyz;
			for ( unsigned j = 2; j < 10; ++j ) {
				const V3 a = m.station( j - 1 ), edge = m.station( j ) - a;
				const auto u =
					std::clamp( simd_dot( centre - a, edge ) / simd_length_squared( edge ), 0.f, 1.f );
				clearance = std::min( clearance, simd_distance( centre, a + u * edge ) - .22f );
				assert( std::abs( simd_length( edge ) - 1.f ) < .0001f );
			}
		}
		const float displacement = -side * m.station( 5 ).x;
		std::printf( "Support z %.1f, y %.1f, %d steps, clearance %.4f, travel %.4f cm\n", z, y, ticks,
					 clearance, displacement );
		assert( clearance >= 0 && simd_all( m.station( 1 ) == g->samples[1].calm ) );
		if ( y )
			assert( std::abs( displacement ) < .00001f );
		else
			assert( displacement > travel - .85f + .22f );
	};
	run( -4.5f, 1, 0, 60, .8f );
	run( -4.5f, -1, 0, 60, .8f );
	run( -5, 1, 0, 60, .8f );
	run( -5, 1, 0, 1, 1.7f );
	run( -4.5f, -1, 0, 1, 1.7f );
	run( -4.5f, 1, 1, 60, .8f );
}
auto twins( bool reversed = false, bool linked = true, float distance = .12f ) {
	auto g = std::make_shared<StrandStudy>();
	g->material = { 1, .9f, 1, 1 };
	g->gravity = { 0, 0, -981 };
	for ( uint8_t i = 0; i < 2; ++i ) {
		const uint8_t member = reversed ? 1 - i : i;
		StrandStudy::Curve c{ uint32_t( g->samples.size() ), 10, 2, 0, 1, 0 };
		if ( linked ) {
			c.wetFamily = 555;
			c.wetSlot = member;
			c.wetCount = 2;
		}
		g->curves.push_back( c );
		for ( unsigned j = 0; j < c.count; ++j )
			g->samples.push_back(
				{ { distance * ( float( member ) - .5f ), 0, -float( j ) * ( member ? .8f : 1.f ) }, .004f } );
	}
	return g;
}
void families() {
	Fixture f;
	auto g = twins();
	auto reordered = twins( true );
	auto separated = twins( false, true, 1.5f );
	auto unlinked = twins( false, false );
	StrandMotion dry, wet, swapped, apart, plain;
	dry.attach( g, f.pose );
	wet.attach( g, f.pose );
	swapped.attach( reordered, f.pose );
	apart.attach( separated, f.pose );
	plain.attach( unlinked, f.pose );
	const StrandMotion::Air rain{ {}, 1 };
	auto width = []( const StrandMotion& m ) { return m.station( 18 ).x - m.station( 7 ).x; };
	for ( int i = 0; i < 180; ++i ) {
		dry.step( f.pose, {}, calm );
		wet.step( f.pose, rain, calm );
		swapped.step( f.pose, rain, calm );
		apart.step( f.pose, rain, calm );
		plain.step( f.pose, rain, calm );
		for ( unsigned j = 0; j < 20; ++j ) {
			assert( simd_all( wet.station( j ) == swapped.station( ( j + 10 ) % 20 ) ) );
			if ( j % 10 < 2 )
				assert( simd_all( wet.station( j ) == g->samples[j].calm ) );
		}
	}
	std::printf( "Unequal wet family lengths, dry gap %.4f wet %.4f beyond reach %.4f cm\n", width( dry ),
				 width( wet ), width( apart ) );
	assert( width( wet ) < width( dry ) - .01f && width( wet ) > 0.f );
	assert( std::abs( width( dry ) - .12f ) < .0001f && std::abs( width( plain ) - width( dry ) ) < .0001f );
	assert( std::abs( width( apart ) - 1.5f ) < .0001f );
	auto replay = wet;
	for ( int i = 0; i < 240; ++i ) {
		const auto air = i < 30 ? rain : StrandMotion::Air{};
		replay.step( f.pose, air, calm );
		wet.step( f.pose, air, calm );
		assert( wet.digest() == replay.digest() );
	}
	assert( std::abs( width( wet ) - width( dry ) ) < .002f );
	auto broken = *g;
	broken.curves[1].wetSlot = 0;
	rejects( [&] { broken.validate(); } );
	broken = *g;
	broken.curves.pop_back();
	broken.samples.resize( 10 );
	rejects( [&] { broken.validate(); } );
}
void activeOnly() {
	Fixture f;
	auto data = twins();
	data->contacts.push_back( { 0, { .85f, 0, -5 }, { .22f, .22f, .22f } } );
	StrandMotion motion;
	motion.attach( data, f.pose );
	V4 key[6]{};
	unsigned calls = 0;
	auto field = [&]( V3 ) {
		++calls;
		return key[0].xyz;
	};
	for ( int i = 0; i < 96; ++i )
		motion.stepActive( f.pose, {}, key, field );
	const auto first = motion.digest();
	const auto before = calls;
	assert( motion.sleeping() && calls > 0 );
	for ( int i = 0; i < 96; ++i )
		motion.stepActive( f.pose, {}, key, field );
	assert( calls == before && motion.digest() == first );
	auto frozen = motion;
	f.bones[0].columns[3].x = -.8f;
	motion.stepActive( f.pose, {}, key, field );
	assert( !motion.sleeping() && calls > before );
	f.bones[0].columns[3].x = 0;
	motion = frozen;
	motion.stepActive( f.pose, { { 1, 0, 0 }, .5f }, key, field );
	assert( !motion.sleeping() );
	motion = frozen;
	key[1].x = .001f;
	motion.stepActive( f.pose, {}, key, field );
	assert( !motion.sleeping() );
	key[1].x = 0;
	motion = frozen;
	auto m = f.pose;
	m.bones = {};
	rejects( [&] { motion.attach( data, m ); } );
	m = f.pose;
	m.head.columns[1].x = .02f;
	rejects( [&] { motion.stepActive( m, {}, key, field ); } );
	m = f.pose;
	m.head.columns[1].w = 1;
	rejects( [&] { motion.stepActive( m, {}, key, field ); } );
	key[0].x = NAN;
	rejects( [&] { motion.stepActive( f.pose, {}, key, field ); } );
	const auto* response = motion.property();
	assert( response == resources::FibreProperty::find( response->uuid ) );
	rejects( [&] { motion.attach( data, f.pose, nullptr ); } );
	const Resource<StrandMotion::Property> unnamed{ {}, response->data };
	rejects( [&] { motion.attach( data, f.pose, &unnamed ); } );
	auto invalid = response->data;
	invalid.bridgeSeconds = 0;
	const Resource<StrandMotion::Property> bad{ response->uuid, invalid };
	rejects( [&] { motion.attach( data, f.pose, &bad ); } );
	assert( motion.digest() == first && frozen.digest() == first );
	motion.reset( f.pose );
	assert( !motion.sleeping() );
}

struct Audit {
	float stretch = 0, swing = 0, excursion = 0, peak = 0;
	unsigned changed = 0;
	std::vector<V3> previous;
	explicit Audit( const StrandStudy& g ) {
		for ( auto p : g.samples )
			previous.push_back( p.calm );
	}
	void measure( const StrandStudy& g, std::span<const StrandFrame> pose ) {
		assert( pose.size() == previous.size() );
		size_t moving = 0;
		for ( const auto& c : g.curves ) {
			bool active = false;
			V3 prior{};
			for ( unsigned j = 0; j < c.count; ++j ) {
				const auto k = c.first + j;
				V3 t{ 1, 0, 0 };
				const auto rest = g.samples[k].calm;
				const auto p = followGuide( pose.data(), guideKey( k ), rest, t );
				assert( std::isfinite( simd_length_squared( p ) ) &&
						std::abs( simd_length( t ) - 1 ) < 1.e-4f );
				const float shift = simd_distance( rest, p );
				if ( j < c.pin || j >= c.count - c.tip )
					assert( simd_all( rest == p ) );
				if ( j ) {
					const float length = simd_distance( rest, g.samples[k - 1].calm );
					stretch = std::max( stretch, std::abs( simd_distance( p, prior ) - length ) / length );
				}
				prior = p;
				if ( shift > .005f )
					active = true;
				peak = std::max( peak, simd_distance( p, previous[k] ) );
				swing = std::max( swing, 2 * std::acos( std::clamp( float( pose[k].swing.w ), 0.f, 1.f ) ) );
				previous[k] = p;
				excursion = std::max( excursion, shift );
			}
			if ( active )
				++moving;
		}
		changed = std::max( changed, unsigned( moving ) );
	}
	void report( const char* name ) const {
		printf( "%s %u curves, max step %.4f cm, excursion %.3f cm, stretch %.5f%%, max swing %.2f deg\n", name,
				changed, peak, excursion, stretch * 100, swing * 57.296f );
		assert( stretch < .003f && swing < 1.42f && peak < 3.f );
	}
};

void air( std::shared_ptr<const StrandStudy> data ) {
	Fixture f;
	StrandMotion m;
	m.attach( data, f.pose );
	Audit a( *data );
	for ( int t = 0; t < 30; ++t ) {
		m.step( f.pose, {}, calm );
		a.measure( *data, m.sample() );
	}
	assert( a.excursion < .005f );
	auto clean = m;
	const auto before = m.digest();
	StrandMotion wet = m;
	for ( int t = 0; t < 360; ++t ) {
		const float phase = std::min( t, 120 ) / 120.f;
		f.pose.yaw = .6f * std::pow( std::sin( 3.14159265f * phase ), 2.f );
		if ( t >= 120 && t < 240 )
			f.pose.origin.x += 500.f * SimulationTick;
		StrandMotion::Air wind{ { 0, t < 120 ? 3.f : 0.f, 0 }, 0 };
		m.step( f.pose, wind, calm );
		a.measure( *data, m.sample() );
		if ( t < 120 ) {
			wind.wetFraction = 1;
			wet.step( f.pose, wind, calm );
			assert( wet.digest() != m.digest() );
		}
	}
	assert( clean.digest() == before && m.digest() != before );
	a.report( "Dry crosswind, yaw, instant start and stop" );
	assert( a.changed >= 1000 && a.excursion > 2.f );
	float residual = 0;
	for ( unsigned j = 0; j < data->samples.size(); ++j )
		residual += simd_distance( m.station( j ), data->samples[j].calm );
	assert( residual / data->samples.size() < .06f );
	m.reset( f.pose );
	for ( unsigned j = 0; j < data->samples.size(); ++j )
		assert( simd_all( m.station( j ) == data->samples[j].calm ) );
	assert( m.digest() != before );
}
void wetSleep() {
	Fixture f;
	auto g = twins();
	auto material = resources::FibreProperty::Combed.data;
	// No acceleration from the bridge. Its state must still converge.
	material.bridgeStiffnessHz2 = 0;
	const Resource<StrandMotion::Property> fluid{ { { 0x96 } }, material };
	StrandMotion motion;
	motion.attach( g, f.pose, &fluid );
	V4 field[6]{};
	const StrandMotion::Air rain{ {}, 1 };
	for ( unsigned i = 0; i < 30; ++i )
		motion.stepActive( f.pose, rain, field, calm );
	assert( !motion.sleeping() );
	for ( unsigned i = 0; i < 180; ++i )
		motion.stepActive( f.pose, rain, field, calm );
	assert( motion.sleeping() );
	motion.stepActive( f.pose, {}, field, calm );
	assert( !motion.sleeping() );
}
void quietGroom( std::shared_ptr<const StrandStudy> g ) {
	Fixture f;
	StrandMotion motion;
	motion.attach( g, f.pose );
	V4 field[6]{};
	for ( int i = 0; i < 48; ++i )
		motion.stepActive( f.pose, {}, field, calm );
	assert( motion.sleeping() );
	const auto held = motion.digest();
	motion.stepActive( f.pose, {}, field,
					   []( V3 ) -> V3 { throw std::logic_error( "Sampled an inactive guide field" ); } );
	assert( motion.digest() == held );
	f.bones[3].columns[3].z = .0001f;
	motion.stepActive( f.pose, {}, field, calm );
	assert( !motion.sleeping() );
}
void inclinedMount( const std::shared_ptr<const StrandStudy>& g ) {
	for ( float angle : { 1.57079632679f, 3.14159265359f } ) {
		Fixture f;
		f.pose.head = simd_matrix4x4( simd_quaternion( angle, V3{ 1, 0, 0 } ) );
		f.bones.fill( f.pose.head );
		StrandMotion active;
		active.attach( g, f.pose );
		V4 key[6]{};
		Audit a( *g );
		const bool inverted = angle > 2.f;
		for ( unsigned i = 0; i < 32; ++i ) {
			active.stepActive( f.pose, { {}, inverted ? 1.f : 0.f }, key, calm );
			a.measure( *g, active.sample() );
		}
		a.report( inverted ? "Inverted wet bank" : "Inclined dry bank" );
		assert( a.changed > 1000 && a.excursion > .5f );
	}
}
// The physical path and the hair-density grid must see the same
// station frames, even when no finger is touching the supported bank.
struct IsolatedCrown : NellGroom::Side {
	static constexpr unsigned required = 0;
};
void opticalTransfer() {
	struct Point {
		V4 p, t;
	};
	using Range = GuideRange<IsolatedCrown>;
	auto g = std::make_shared<StrandStudy>();
	g->material = { 1, .9f, 1, 1 };
	g->gravity = { 0, 0, -981 };
	g->curves.push_back( { 0, 10, 2, 0, 1, 0 } );
	std::array<Point, 10> knots{};
	std::array<uint32_t, 10> keys{};
	for ( unsigned j = 0; j < 10; ++j ) {
		V3 p{ -2, -6, 156.f - j };
		g->samples.push_back( { p, .004f } );
		knots[j] = { simd_make_float4( p, .004f ), { 0, 0, -1, float( j ) / 9.f } };
		if ( j >= 2 )
			keys[j] = guideKey( j );
	}
	g->contacts.push_back( { 0, { -1.15f, -6, 151.5f }, { .22f, .22f, .22f } } );
	Fixture f;
	StrandMotion motion;
	motion.attach( g, f.pose );
	GuideLight<IsolatedCrown> field;
	const Range range{ 0, 10, 8 };
	field.prepare( knots, std::span( &range, 1 ), std::vector<float>( CrownSide * CrownSide * CrownSide ),
				   keys );
	TempleState state{};
	auto moment = [&] {
		auto volume = field.sample( state, motion.sample() );
		double area = 0, x = 0;
		for ( size_t i = 0; i < volume.size(); ++i ) {
			area += volume[i];
			x += float( i % CrownSide ) * volume[i];
		}
		assert( area > 0 );
		return std::pair{ area, x / area };
	};
	const auto first = moment();
	try {
		(void)field.sample( state, motion.sample().first( 4 ) );
		throw std::runtime_error( "Accepted a truncated optical guide pose" );
	} catch ( const std::logic_error& ) {
	}
	for ( unsigned i = 0; i < 60; ++i ) {
		f.bones[0].columns[3].x = -.8f * float( i + 1 ) / 60.f;
		motion.step( f.pose, {}, calm );
	}
	const auto current = moment();
	const auto follower = poseFibre( RibbonRear, 8, 0, false, IsolatedCrown::surface(),
									 FibreSite{ knots[5].p.xyz, knots[5].t.xyz }, keys[5],
									 motion.sample().data(), state, state.support );
	assert( simd_distance( follower.p, motion.station( 5 ) ) < .0001f );
	assert( follower.p.x < knots[5].p.x - .1f && current.second < first.second - .005 );
	assert( std::abs( first.first - current.first ) / first.first < .001 );
	f.bones[0] = matrix_identity_float4x4;
	motion.reset( f.pose );
	assert( moment() == first );
	std::printf( "Optical centre %.5f to %.5f cells, follower travel %.4f cm\n", first.second, current.second,
				 knots[5].p.x - follower.p.x );
}
void linkImpulse() {
	// A full collision correction can collapse a short link or reverse
	// the centred direction. The rest tangent disambiguates a zero chord.
	const V3 along{ 1, 0, 0 };
	assert( simd_all( fibreAxis( V3{}, along ) == along ) );
	assert( simd_all( fibreAxis( V3{ 0, 2, 0 }, along ) == V3{ 0, 1, 0 } ) );
	struct Row {
		V3 edge;
		float inverse, rhs;
	};
	Row rows[4]{};
	V3 p[4]{};
	const auto project = [&]( unsigned last, const auto& inv ) {
		for ( unsigned pass = 0; pass < 4; ++pass )
			fibreTension(
				1, last, rows, [&]( unsigned j ) -> V3& { return p[j]; }, inv, []( unsigned ) { return 1.f; },
				[&]( unsigned ) { return along; } );
	};
	// A folded free end at the root cannot get a direction by dividing
	// by a tiny number. Both links must unfold from the common origin.
	project( 2, []( unsigned j ) { return j ? 1.f : 0.f; } );
	assert( simd_all( p[0] == V3{} ) && simd_distance( p[1], along ) < 1.e-5f &&
			simd_distance( p[2], 2.f * along ) < 1.e-5f );
	p[1] = .25f * along;
	p[2] = 2.65f * along;
	p[3] = 3.f * along;
	project( 3, []( unsigned j ) { return j == 1 || j == 2 ? 1.f : 0.f; } );
	for ( unsigned j = 0; j < 4; ++j )
		assert( simd_distance( p[j], float( j ) * along ) < 1.e-5f );
	// With unequal free masses, the centre of mass cannot translate.
	p[0] = {};
	p[1] = 2.f * along;
	project( 1, []( unsigned j ) { return j ? .25f : 1.f; } );
	assert( simd_distance( p[0] + 4.f * p[1], 8.f * along ) < 1.e-5f &&
			std::abs( simd_distance( p[0], p[1] ) - 1.f ) < 1.e-5f );
}
void atmosphere() {
	auto data = twins();
	Fixture f;
	V4 key[6]{};
	auto air = [&]( float density ) {
		StrandMotion active, control;
		active.attach( data, f.pose );
		control = active;
		for ( int i = 0; i < 16; ++i ) {
			active.stepActive( f.pose, { { 0, 2, 0 }, 0, density }, key, calm );
			control.stepActive( f.pose, { { 0, 2, 0 }, 0 }, key, calm );
		}
		if ( density == physics::referenceAirKgM3 )
			assert( control.digest() == active.digest() );
		return float( active.station( 7 ).y ) - float( data->samples[7].calm.y );
	};
	const float warm = physics::airDensityKgM3( 38, 1 ), cold = physics::airDensityKgM3( -10, 0 );
	const float a = air( warm ), b = air( physics::referenceAirKgM3 ), c = air( cold );
	std::printf( "Air-density response %.5f kg/m3 %.5f cm, reference %.5f cm, %.5f kg/m3 %.5f cm\n", warm, a, b,
				 cold, c );
	assert( cold > warm && c > b && b > a && a > 0 );
	StrandMotion fixed;
	fixed.attach( data, f.pose );
	for ( int i = 0; i < 90; ++i )
		fixed.stepActive( f.pose, {}, key, calm );
	assert( fixed.sleeping() );
	const auto hold = fixed.digest();
	for ( float rho : { 0.f, -1.f, float( NAN ), float( INFINITY ) } ) {
		rejects( [&] { fixed.stepActive( f.pose, { {}, 0, rho }, key, calm ); } );
		assert( fixed.digest() == hold );
	}
	fixed.stepActive( f.pose, { {}, 0, cold }, key, calm );
	assert( !fixed.sleeping() && fixed.digest() != hold );
	for ( unsigned j = 0; j < data->samples.size(); ++j )
		assert( simd_all( fixed.station( j ) == data->samples[j].calm ) );
}
void airborne() {
	// The ground trace receives the same lateral motion and local front.
	// Turn two short straight guides outward so the change in vertical
	// support acts across the shaft and is observable at a free tip.
	auto g = twins();
	for ( auto& station : g->samples ) {
		station.calm.y = station.calm.z;
		station.calm.z = 0;
	}
	bool stable = true;
	for ( float gust : { 0.f, 13.f } )
		for ( float travel : { 0.f, 540.f } )
			for ( float wet : { 0.f, .75f } ) {
				Fixture f;
				StrandMotion flight, ground;
				V4 field[6]{};
				flight.attach( g, f.pose );
				ground = flight;
				float low = 0, high = 0, catchLow = 0, stretch = 0, step = 0;
				const float density = physics::airDensityKgM3( 10, .8f );
				for ( int i = -24; i <= 300; ++i ) {
					const float t = std::max( 0, i ) * SimulationTick;
					const float height = std::max( 0.f, t * ( 210.f - .5f * physics::gravityCmS2 * t ) );
					if ( i > -24 && i <= 25 )
						f.pose.origin.x += travel * SimulationTick;
					f.pose.origin.z = height;
					auto level = f.pose;
					level.origin.z = 0;
					const float x = i < 0 ? 0.f : i < 25 ? -gust : i < 52 ? gust : 0.f;
					const StrandMotion::Air air{ { x, 0, 0 }, wet, density };
					const V3 prior = flight.station( 9 );
					flight.stepActive( f.pose, air, field, calm );
					ground.stepActive( level, air, field, calm );
					const V3 tip = flight.station( 9 );
					const float dz = tip.z - ground.station( 9 ).z;
					if ( i <= 0 )
						assert( flight.digest() == ground.digest() );
					else if ( i <= 12 )
						low = std::min( low, dz );
					else if ( i < 52 )
						high = std::max( high, dz );
					else
						catchLow = std::min( catchLow, dz );
					step = std::max( step, simd_distance( prior, tip ) );
					for ( const auto& curve : g->curves ) {
						for ( unsigned j = 0; j < curve.count; ++j ) {
							const auto k = curve.first + j;
							const auto p = flight.station( k );
							assert( std::isfinite( simd_length_squared( p ) ) );
							if ( j < curve.pin )
								assert( simd_all( p == g->samples[k].calm ) );
							if ( j > 0 ) {
								const auto rest = simd_distance( g->samples[k].calm, g->samples[k - 1].calm );
								stretch = std::max(
									stretch,
									std::abs( simd_distance( p, flight.station( k - 1 ) ) / rest - 1.f ) );
							}
						}
					}
				}
				const float error = simd_distance( flight.station( 9 ), ground.station( 9 ) );
				std::printf( "Flight travel %.0f cm/s, gust %.0f m/s, wet %.2f, delta z %.3f %.3f %.3f, step "
							 "%.3f, residual %.5f cm, strain %.5f%%\n",
							 travel, gust, wet, low, high, catchLow, step, error, 100 * stretch );
				stable = stable && low < -.05f && high > .05f && catchLow < -.05f && error < .01f &&
						 stretch < .003f && step < 3.f;
			}
	assert( stable );
}
void gustTransitions( const std::shared_ptr<const StrandStudy>& data ) {
	// A moving front can enter or leave a strand within one field sample.
	// Compare two gauges at the same weather exposure, including an
	// unrelated still-air control and the release after the wind reverses.
	for ( float wet : { 0.f, 1.f } )
		for ( float gauge : { .0018f, .006f } ) {
			Fixture f;
			auto g = std::make_shared<StrandStudy>();
			g->gravity = { 0, 0, -981 };
			g->material = { 1, .9f, 1, 1 };
			g->curves.push_back( { 0, 12, 2, 0, 1, 0 } );

			for ( unsigned j = 0; j < 12; ++j )
				g->samples.push_back( { { 0, 0, -float( j ) }, gauge } );
			StrandMotion live;
			live.attach( g, f.pose );
			auto dry = live;
			V4 key[6]{};
			float rise = 0, reverse = 0, maximum = 0;
			for ( int i = 0; i < 460; ++i ) {
				const float wind = i < 120 ? 13.f : i < 240 ? -13.f : 0.f;
				const V3 prior = live.station( 11 );
				live.stepActive( f.pose, { { 0, wind, 0 }, wet }, key, calm );
				dry.stepActive( f.pose, {}, key, calm );
				const auto tip = live.station( 11 );
				if ( i < 120 )
					rise = std::max( rise, float( tip.y ) );
				else if ( i < 240 )
					reverse = std::min( reverse, float( tip.y ) );
				maximum = std::max( maximum, simd_distance( prior, tip ) );
				for ( unsigned j = 1; j < 12; ++j ) {
					assert( simd_all( dry.station( j ) == g->samples[j].calm ) );
					assert( std::abs( simd_distance( live.station( j ), live.station( j - 1 ) ) - 1.f ) <
							.0001f );
				}
				assert( simd_all( live.station( 1 ) == g->samples[1].calm ) );
			}
			const float residual = simd_distance( live.station( 11 ), g->samples[11].calm );
			std::printf(
				"Gust %.4f cm gauge, wet %.2f, positive %.3f, negative %.3f, peak %.3f, residual %.4f cm\n",
				gauge, wet, rise, reverse, maximum, residual );
			assert( rise > .2f && reverse < -.2f && maximum < 3.f && residual < .05f );
		}

	// A 13 m/s gust on a 3 m/s baseline, directed against a wearer
	// travelling at 5.4 m/s, then opposed and finally removed.
	Fixture f;
	StrandMotion active;
	active.attach( data, f.pose );
	V4 key[6]{};
	Audit result( *data );
	for ( int i = 0; i < 64; ++i ) {
		f.pose.origin.y -= 540.f * SimulationTick;
		float gust = i < 16 ? 13.f : i < 32 ? -13.f : 0.f;
		const StrandMotion::Air air{ { 0, 3.f + gust, 0 }, i < 16 ? 0.f : .75f };
		active.stepActive( f.pose, air, key, calm );
		result.measure( *data, active.sample() );
	}
	result.report( "Moving front, opposing travel and wet transition" );
	assert( result.changed > 1000 && result.excursion > .5f );
	// Add a vertical launch, abrupt midair horizontal stop and touchdown
	// to the moving field. All three solvers see the same air and mount.
	Fixture full;
	StrandMotion guides;
	guides.attach( data, full.pose );
	Audit landing( *data );
	HairMotion rear;
	TempleMotion sides;
	TempleState side{};
	CollarPose collar{};
	for ( int d = 0; d < 2; ++d )
		collar.stone[d] = { .96f, d ? 7.2f : -7.2f, 147.7f, 1.f };
	float sideStep = 0, backStep = 0;
	const float density = physics::airDensityKgM3( 12, .95f );
	for ( int i = -8; i < 76; ++i ) {
		const float t = std::max( i, 0 ) * SimulationTick;
		full.pose.origin.z = std::max( 0.f, t * ( 210.f - .5f * physics::gravityCmS2 * t ) );
		if ( i > -8 && i <= 25 )
			full.pose.origin.y -= 540.f * SimulationTick;
		const float gust = i < 0 ? 0.f : i < 25 ? 13.f : i < 52 ? -13.f : 0.f;
		const StrandMotion::Air air{ { 0, gust, 0 }, i < 25 ? 0.f : .75f, density };
		const auto old = side;
		const V3 last = key[5].xyz;
		const auto m = full.pose.head;
		const auto p = full.pose.origin;
		rear.step( m, m, p, 0, i == -8, key, air.windMps, air.wetFraction, density );
		if ( i > -8 )
			backStep = std::max( backStep, simd_distance( key[5].xyz, last ) );
		sides.step( m, m, p, 0, {}, collar, i == -8, side, air.windMps, air.wetFraction, density );
		for ( int g = 0; g < 18; ++g )
			for ( int j = 0; j < 13; ++j ) {
				assert( std::isfinite( simd_length_squared( side.shift[g][j].xyz ) ) );
				sideStep = std::max( sideStep, simd_distance( side.shift[g][j].xyz, old.shift[g][j].xyz ) );
			}
		guides.stepActive( full.pose, air, key, [&]( V3 x ) {
			V3 ignored{};
			return hairPoint( key, x, 1, ignored ) - hairPoint( NellGroom::Back::calm, x, 1, ignored );
		} );
		landing.measure( *data, guides.sample() );
	}
	std::printf( "Airtime rear control peak %.4f cm, side peak %.4f cm\n", backStep, sideStep );
	landing.report( "Gust, airtime, stop, reversal, landing and release" );
	assert( landing.changed > 1000 && backStep > .1f && backStep < 3.f && sideStep > .1f && sideStep < 3.f );
}
void workerReplay( const std::shared_ptr<const StrandStudy>& data ) {
	Fixture f;
	StrandMotion active;
	active.attach( data, f.pose );
	auto serial = active;
	V4 field[6]{};
	StrandHistory pictures;
	pictures.update( active.sample(), true );
	const auto prior = strandStamp( pictures.current() );
	for ( unsigned i = 0; i < 4; ++i ) {
		f.pose.yaw = .02f * i;
		f.bones[3].columns[3].z = .18f * i;
		StrandMotion::Air air{ { 1, 0, 0 }, i == 0 ? 0.f : 1.f };
		auto bulk = [&]( V3 ) { return field[0].xyz; };
		field[0].z = .1f * i;
		active.stepActive( f.pose, air, field, bulk );
		// Nested jobs use the inline dispatcher on this same implementation.
		jobs::parallelFor( 1, 1, [&]( size_t ) { serial.stepActive( f.pose, air, field, bulk ); } );
		assert( active.digest() == serial.digest() );
		assert( strandStamp( active.sample() ) == strandStamp( serial.sample() ) );
	}
	pictures.update( active.sample(), false );
	assert( strandStamp( pictures.previous() ) == prior && strandStamp( pictures.current() ) != prior );
	const auto held = active.digest();
	pictures.update( active.sample(), true );
	assert( strandStamp( pictures.current() ) == strandStamp( pictures.previous() ) &&
			active.digest() == held );
}

void playable( std::shared_ptr<const StrandStudy> data ) {
	City city;
	city.stream( {} );
	Cast cast;
	Rig r;
	r.attachStrands( data );
	auto again = r;
	const auto start = again.digest();
	Audit a( *data );
	for ( int i = 0; i < 360; ++i ) {
		auto move = [&]( Rig& actor ) {
			const V2 wish = i < 80 ? V2{ 1, 0 } : i < 180 ? V2{ .7f, -.7f } : i < 225 ? V2{ -1, 0 } : V2{};
			actor.stepTick( wish, i < 180, city, cast, i == 75 );
		};
		move( r );
		if ( i == 0 )
			assert( again.digest() == start );
		move( again );
		assert( r.digest() == again.digest() );
		a.measure( *data, r.strandFrames() );
	}
	a.report( "Playable sprint, jump, turn, release" );
	assert( a.excursion > .5f && a.changed > 1000 );
}
} // namespace
int main() {
	// Reflect two consecutive offsets on the same axis. This used to
	// leave the exact same stamp even when both samples moved.
	for ( unsigned axis = 0; axis != 3; ++axis ) {
		StrandFrame pair[] = { StrandFrame::identity(), StrandFrame::identity() };
		pair[0].offset[axis] = .38f;
		pair[1].offset[axis] = .25f;
		const auto before = strandStamp( pair );
		for ( auto& frame : pair )
			frame.offset[axis] = -frame.offset[axis];
		if ( strandStamp( pair ) == before )
			throw std::logic_error( "Reversed strand history escaped detection" );
	}
	const auto probe = anchors::observe();
	if ( probe.caught != 2 || probe.eligible != 2 || probe.clear != 2 || !probe.directSweep ||
		 !probe.cutDigest || probe.followingCm <= 0 || probe.staleCm != 0 )
		throw std::logic_error( "Missing live hand or post-cut motion" );
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	single();
	linkContact();
	families();
	activeOnly();
	const auto study = Drape{}.study();
	workerReplay( study );
	linkImpulse();
	atmosphere();
	airborne();
	gustTransitions( study );
	wetSleep();
	quietGroom( study );
	inclinedMount( study );
	opticalTransfer();
	air( study );
	playable( study );
}
