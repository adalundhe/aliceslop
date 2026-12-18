// The real courtier mesh against deliberately small synthetic moving
// receiver sets. The full playable rig and its lighting are separate tests.
#include "Game/Enemies/CourtContact.hpp"
#include "Game/Enemies/CourtSurface.hpp"
#include <cstdio>
#include <source_location>

using namespace orra;
namespace {
void check( bool condition, const std::source_location loc = std::source_location::current() ) {
	if ( !condition )
		throw std::runtime_error( "Court contact line " + std::to_string( loc.line() ) );
}
void reject( const auto& f ) {
	try {
		f();
	} catch ( const std::logic_error& ) {
		return;
	} catch ( const std::runtime_error& ) {
		return;
	}
	check( false );
}
constexpr float dt = 1.f / 120.f;
constexpr uint32_t instance = 540023;
float phase( int tick ) {
	float age = tick * dt;
	return std::clamp( age < 2.08f ? .65f * age / 2.08f : .65f + .35f * ( age - 2.08f ) / 1.07f, 0.f, 1.f );
}
void bindings( Mesh& mesh, court::Landing& face ) {
	for ( unsigned i = 0; i < CourtCount; ++i )
		check( court::anatomy( i ).valid() );
	reject( [] { court::anatomy( CourtCount ); } );
	reject( [] { court::contactShape( CourtOrbit ); } );
	reject( [&] { face.bind( mesh, mesh.vertices.size() ); } );
	reject( [&] { face.bind( mesh, 7 ); } );
	auto& temple = mesh.vertices.at( 33733 );
	const auto old = temple;
	temple.uv.w = 5.f;
	reject( [&] { face.bind( mesh, 0 ); } );
	temple = old;
	temple.p.z -= 1.f;
	reject( [&] { face.bind( mesh, 0 ); } );
	temple = old;
	temple.n.xyz = V3{};
	reject( [&] { face.bind( mesh, 0 ); } );
	temple = old;
	face.bind( mesh, 0 );
	uint32_t seen = 0;
	for ( const auto& v : mesh.vertices )
		seen |= 1u << court::part( v );
	check( seen == ( 1u << CourtCount ) - 1 );
}

enum class Route { Centre, Left, Right, High, Far, Calf, Retreat, Run, Behind, Blind, Glance, Turn, Wrong };
Receiver receptor( Route mode ) {
	Receiver r{};
	for ( auto& m : r.frame )
		m = matrix_identity_float4x4;
	if ( mode == Route::Blind )
		return r;
	if ( mode == Route::Glance || mode == Route::Turn || mode == Route::Wrong ) {
		r.gloves.body.put( applause::Receipt::Edging, V3{ 18, 0, 174 }, 3.5f, anatomy::Carried );
		if ( mode != Route::Glance )
			r.parryTarget = instance + uint32_t( mode == Route::Wrong );
	}
	if ( mode == Route::Calf )
		r.gloves.body.put( applause::Receipt::Legs, V3{ 2, 0, 20 }, 5.f, anatomy::CalfR );
	else
		r.gloves.body.put( applause::Receipt::Head, V3{ 3, 0, 159 }, 8.6f, anatomy::Head );
	return r;
}

struct Result {
	int delivered = 0, returned = 0, first = -1;
	unsigned site = 0, enemy = 0;
	float normal = 0, accel = 0, recoil = 0, wheel = 0, eye = 0, rack = 0;
	uint64_t state = 0;
};

Result play( const court::Landing& face, Route mode ) {
	Result out;
	impact::Exchange exchange;
	exchange.select( instance );
	CourtDrive drive;
	Actor actor{};
	actor.instance = instance;
	actor.pos = { 640, 0, 0 };
	auto r = receptor( mode );
	for ( int lap = 0; lap < 1 + int( mode == Route::Turn ); ++lap ) {
		for ( int i = 1; i <= 378; ++i ) {
			const float t = phase( i );
			auto point = V3{};
			switch ( mode ) {
				case Route::Left:
					point.y = -105.f;
					break;
				case Route::Right:
					point.y = 105.f;
					break;
				case Route::Far:
					point.x = -130.f;
					break;
				case Route::High:
					point.z = 253.f;
					break;
				case Route::Run:
					point.y = std::clamp( float( i - 178 ) * 1.45f, 0.f, 75.f );
					break;
				case Route::Behind:
					point.x = 108.f;
					break;
				default:
					break;
			}
			exchange.begin( r, point, dt );
			const bool retreat = mode == Route::Retreat && i > 202;
			drive.bind( exchange.injuries( instance ) );
			drive.step( dt, t, 0.f, retreat );
			actor.phase = t;
			const BodyLoad load = actor.load = { drive.pressure(), drive.strain() };
			const bool accepted = face.deliver( exchange, r, drive, actor, retreat );
			check( accepted == bool( exchange.delivered().count ) );
			check( court::valid( load ) );
			check( simd_all( load.pressure == drive.pressure() ) && simd_all( load.strain == drive.strain() ) );
			if ( exchange.delivered().count || exchange.returns().size() ) {
				check( lap == 0 && out.first < 0 && drive.contacted() );
				out.first = i;
				reject( [&] { drive.receive( 1.f, 0.f ); } );
				check( !face.deliver( exchange, r, drive, actor, false ) );
			}
			if ( accepted ) {
				check( exchange.delivered().count == 1 );
				const auto& h = exchange.delivered().records[0];
				check( h.valid() && h.source == instance && h.recipient == impact::nell );
				check( h.shape.object == impact::Object::Porcelain || h.shape.object == impact::Object::Steel );
				out.delivered++;
				out.site = h.site.part;
				out.normal = simd_dot( h.contact.normal, h.contact.velocityMps );
				out.accel = simd_length( h.contact.accelerationMps2 );
				check( out.normal > 0 && out.accel > 0 );
			}
			for ( const auto& event : exchange.returns() ) {
				check( event.hit.source == impact::nell && event.hit.recipient == instance );
				check( event.hit.site.part == CourtTemple && event.turned() == ( mode == Route::Turn ) );
				check( event.response.change == impact::Change::Crack &&
					   event.response.debris == impact::Debris::Chip );
				check( event.disabled == ( mode == Route::Turn ) );
				const auto& injury = exchange.injuries( instance );
				check( injury.part( CourtTemple ).integrityLoss > 0 &&
					   injury.part( CourtEyeLeft ).integrityLoss == 0.f );
				check( injury.snapshot().surface.front().material == impact::Medium::Porcelain );
				out.returned++;
				out.enemy = event.hit.site.part;
			}
			if ( !lap && out.first > 0 && i > out.first && i < out.first + 20 )
				out.recoil = std::max( out.recoil, load.pressure.x );
			if ( lap ) {
				out.rack = std::max( out.rack, load.pressure.x );
				const auto pose = courtJoints( load, t );
				out.wheel = std::max( out.wheel, pose.link[0].shift.x );
				const V3 pin{ -18.5f, 13.7f, 394.f }, plate{ 19.6f, 20.2f, 389.4f };
				auto travel = [&]( V3 p ) {
					return simd_distance( moveLink( p, pose.link[5], false ),
										  moveLink( p, pose.link[24], false ) );
				};
				check( travel( pin ) < .001f );
				out.eye = std::max( out.eye, travel( plate ) );
				if ( t > .43f && t < .65f )
					check( !drive.available() );
			}
			out.state = std::rotl( out.state, 11 ) ^ drive.digest() ^ exchange.digest();
		}
	}
	return out;
}
void response() {
	CourtDrive a, b;
	const auto old = a.digest();
	reject( [&] { a.receive( -1.f, 0.f ); } );
	reject( [&] { a.receive( 0.f, 1.1f ); } );
	check( a.digest() == old );
	a.receive( 23.f, 1.f );
	b.receive( 151.f, -1.f );
	a.step( dt, .609f, 0, false );
	b.step( dt, .609f, 0, false );
	check( a.pressure().x > 0 && b.pressure().x > a.pressure().x );
	check( a.strain().w * b.strain().w < 0 );
	const auto stopped = b.digest();
	b.step( 0, .61f, 0, false );
	check( stopped == b.digest() );
	impact::Record saved{};
	saved.parts[CourtEyeLeft].inhibition = .87f;
	const auto oneEye = court::loss( impact::Injuries( saved ) );
	check( !oneEye.jammed && oneEye.socket > .86f );
	saved.parts[CourtSpring].disabled = true;
	const auto jam = court::loss( impact::Injuries( saved ) );
	check( jam.jammed && jam.clutch == 1 );
	saved.parts[CourtTemple].inhibition = .91f;
	saved.parts[CourtSleeveLeft].inhibition = .37f;
	auto resting = CourtDrive::parked( impact::Injuries( saved ) );
	const BodyLoad parked{ resting.pressure(), resting.strain() };
	check( !resting.available() && !resting.committed() && !resting.contacted() );
	check( parked.pressure.y == 1.f && parked.pressure.w > .8f && parked.strain.y > .06f &&
		   parked.strain.w > .24f );
	resting.step( dt, phase( 1 ), 0, false );
	check( simd_all( resting.pressure() == parked.pressure ) && simd_all( resting.strain() == parked.strain ) );
	check( CourtDrive::parked( {} ).digest() == CourtDrive{}.digest() );
}
} // namespace

int main() {
	Mesh mesh;
	court::appendCourt( mesh );
	court::Landing face;
	bindings( mesh, face );
	response();
	const auto centre = play( face, Route::Centre );
	check( centre.delivered == 1 && centre.returned == 0 && centre.site == anatomy::Head &&
		   centre.recoil > 0.f );
	check( centre.state == play( face, Route::Centre ).state );
	const auto foot = play( face, Route::Calf );
	check( foot.delivered == 1 && foot.site == anatomy::CalfR && foot.first > centre.first );
	check( play( face, Route::Behind ).delivered == 1 );
	for ( auto off :
		  { Route::Left, Route::Right, Route::High, Route::Far, Route::Retreat, Route::Run, Route::Blind } )
		check( play( face, off ).first < 0 );
	const auto glance = play( face, Route::Glance );
	check( glance.delivered == 1 && glance.returned == 1 && glance.site == anatomy::Carried );
	const auto wrong = play( face, Route::Wrong );
	check( wrong.returned == 1 && wrong.delivered == 1 );
	const auto turn = play( face, Route::Turn );
	check( turn.delivered == 0 && turn.returned == 1 && turn.enemy == CourtTemple );
	check( turn.state == play( face, Route::Turn ).state );
	check( turn.wheel < 24.f && turn.eye > 18.f && turn.rack > .15f && turn.rack < .22f );
	printf( "Court contact: head %d (%.2f m/s, %.2f m/s^2), calf %d, turn %d, next travel %.2f, plate %.2f, "
			"rack %.3f\n",
			centre.first, centre.normal, centre.accel, foot.first, turn.first, turn.wheel, turn.eye,
			turn.rack );
}
