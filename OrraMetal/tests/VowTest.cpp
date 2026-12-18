// Light native test of the same pose, probe and piece mapping as play.
// No clock from a movie. The small arm fixture is deliberately synthetic.
#include "Game/Enemies/VowDrive.hpp"
#include "Game/Enemies/VowSurface.hpp"
#include <source_location>
#include <limits>
#include <cstdio>

namespace {
using namespace orra;
using namespace orra::vow;
using Body = applause::Receipt;
constexpr float tick = 1.f / 120;
constexpr int ticks = 660;
static_assert( period * 120.f == ticks );

void check( bool ok, const std::source_location& where = std::source_location::current() ) {
	if ( !ok )
		throw std::runtime_error( "Handclasp failed at " + std::to_string( where.line() ) );
}
void invalid( const auto& f ) {
	try {
		f();
	} catch ( const std::exception& ) {
		return;
	}
	throw std::runtime_error( "Handclasp accepted missing or invalid data" );
}

Body receiver() {
	Body body;
	const V3 elbow = { -7.2f, -20.84f, 108.6f }, wrist = { 11.18f, -7.4f, 108.2f };
	body.put( Body::Free, elbow, 4.8f );
	body.put( Body::Free, mix( elbow, wrist, .34f ), 4.5f );
	body.put( Body::Free, mix( elbow, wrist, .66f ), 4.2f );
	body.put( Body::Free, wrist, 3.72f );
	return body;
}
void validate() {
	invalid( [] { joints( {}, NAN ); } );
	invalid( [] { joints( { { 640.f, 0, 0, 0 }, {} }, .31f ); } );
	invalid( [] { joints( {}, 2.1f ); } );
	invalid( [] { joints( {}, 0.f, -.001f ); } );
	invalid( [] { joints( { { 0, NAN, 0, 0 }, {} }, 0.f ); } );
	invalid( [] { part( V4{ 0, 0, 0, NAN } ); } );
	invalid( [] { part( V4{ 0, 0, 0, 1.12f } ); } );
	invalid( [] { part( V4{ 0, 0, 0, Count } ); } );
	invalid( [] { vow::anatomy( 23 ); } );
	invalid( [] { armSite( {}, V3{}, Proximal ); } );
	invalid( [] {
		auto b = receiver();
		b.start[1] = std::numeric_limits<unsigned>::max();
		armSite( b, {}, Elbow );
	} );
	invalid( [] { Drive{}.advance( -tick, 0, {}, receiver(), false ); } );
	invalid( [] { Drive{}.accept( NAN ); } );
	invalid( [] { contact( {}, unsigned( std::size( probes ) ) ); } );
	check( shape.valid() && std::abs( shape.massKg - vow::anatomy( Needle ).coupledKg ) < 1.e-5f );
	V3 v{ .27f, -8.f, 2.f };
	check( simd_all( turn( turn( v ) ) == v ) );
	check( simd_all( armSite( receiver(), 640.f * X, Elbow ).xyz == ( V3{ 647.2f, 20.84f, 108.6f } ) ) );
}

void bindings() {
	Mesh model;
	append( model );
	verify( model );
	std::array<bool, impact::Location::capacity> present{};
	size_t terminal = model.vertices.size();
	for ( size_t i = 0; i < model.vertices.size(); i++ ) {
		auto& v = model.vertices[i];
		auto slot = part( v.uv );
		check( vow::anatomy( slot ).valid() );
		present[slot] = true;
		if ( slot == Needle && v.p.z == pointLength )
			terminal = i;
	}
	check( std::count( present.begin(), present.end(), true ) == 23 );
	auto& endpoint = model.vertices.at( terminal );
	auto mark = endpoint;
	endpoint.p.z -= .52f;
	invalid( [&] { verify( model ); } );
	endpoint = mark;
	auto entry = model.vertices.front();
	model.vertices.front().uv.w = 31.f;
	invalid( [&] { verify( model ); } );
	model.vertices.front() = entry;
	model.vertices.front().p.w = 61.f;
	invalid( [&] { verify( model ); } );
	model.vertices.front() = entry;
	auto i = model.indices[1];
	model.indices[1] = model.indices[2];
	invalid( [&] { verify( model ); } );
	model.indices[1] = i;
	verify( model );
	auto rest = joints( {}, 0 );
	for ( float phase :
		  { 0.f, .26f, .462f, .597f, .614f, .649f, .816f, 1.f, 1.31f, 1.614f, 1.646f, 1.89f, 2.f } ) {
		const auto pose = joints( {}, phase );
		auto tipVertex = vowPoint( mark.p.xyz, mark.uv, pose, false );
		check( simd_distance( tipVertex, contact( pose, 0 ) ) < .0001f );
		float lowest = 1.e6f;
		for ( const auto& v : model.vertices ) {
			auto p = vowPoint( v.p.xyz, v.uv, pose, false );
			auto n = vowPoint( v.n.xyz, v.uv, pose, true );
			check( std::isfinite( simd_length_squared( p ) ) &&
				   std::abs( simd_length_squared( n ) - 1.f ) < .0001f );
			if ( phase == 1.f || phase == 2.f )
				check( simd_distance( p, vowPoint( v.p.xyz, v.uv, rest, false ) ) < .001f );
			lowest = std::min( lowest, p.z );
		}
		check( std::abs( lowest ) < .01f );
	}
	const auto done = joints( {}, 1.65f, 1.f );
	auto center = site( done, Rib, {} );
	for ( const auto& v : model.vertices )
		check( simd_distance( center, vowPoint( v.p.xyz, v.uv, done, false ) ) < .001f );
}

void coupled( const Fingers& f ) {
	for ( int slot : { RightThigh, LeftThigh } ) {
		check( simd_distance( site( f, slot, thigh * Z ), site( f, slot + 1, {} ) ) < .001f );
		check( simd_distance( site( f, slot + 1, calf * Z ), site( f, slot + 2, {} ) ) < .001f );
	}
	for ( int slot : { OpenArm, LeadArm } ) {
		check( simd_distance( site( f, slot, upper * Z ), site( f, slot + 1, {} ) ) < .001f );
		check( simd_distance( site( f, slot + 1, lower * Z ), site( f, slot + 2, {} ) ) < .001f );
	}
	for ( unsigned finger = Thumb; finger <= Little; ++finger ) {
		const auto pivots = f.link[finger].pivot;
		for ( int h = 0; h < 2; h++ ) {
			const auto hinge = Z * ( h ? pivots.w : pivots.x );
			const auto uv = V4{ 0, 0, float( h ), float( finger ) };
			auto v = vowPoint( hinge, uv, f, false );
			auto next = vowPoint( hinge, uv + V4{ 0, 0, 1, 0 }, f, false );
			check( simd_distance( v, next ) < .001f );
		}
	}
}

enum Attempt { Stationary, Dodge, Broken, Blind, Release };
void call( int index, Attempt type ) {
	const auto target = type == Blind ? Body{} : receiver();
	const bool strike = type == Stationary;
	Drive d;
	Injuries loss{};
	if ( type == Broken )
		loss[LeadElbow] = { .inhibition = 1.f, .disabled = true };
	auto last = joints( wounded( {}, loss ), float( index ) );
	V3 previous = 640.f * X;
	float remaining = 0;
	int count = 0, station = -1;
	for ( int k = 1; k <= ticks; ++k ) {
		const auto p = float( index ) + float( k ) / ticks;
		const auto player = 640.f * X + ( type == Dodge ? 75.f * step( float( k ), 317, 383 ) : 0.f ) * Y;
		const auto pose = wounded( d.advance( tick, p, player, target, type == Release && k >= 301 ), loss );
		const auto f = joints( pose, p );
		coupled( f );
		// Both plates cannot leave the street together. Once a foot
		// is down, the same points must continue to support the body.
		bool steady = false;
		for ( auto boot : { RightFoot, LeftFoot } ) {
			auto heel = site( f, boot, V3{ 0, 0, -18 } );
			auto other = site( last, boot, V3{ 0, 0, -18 } );
			if ( std::abs( heel.z ) < .001f && std::abs( other.z ) < .001f ) {
				check( simd_distance( heel, other ) < .011f );
				steady = true;
			}
		}
		check( steady );
		check( std::abs( site( f, Seat, {} ).z - site( last, Seat, {} ).z ) < 2.2f );
		for ( unsigned i = 0; i < Count; i++ ) {
			auto cosine = std::abs( simd_dot( last.link[i].rotation, f.link[i].rotation ) );
			check( cosine > .997f );
		}
		if ( k == 468 )
			remaining = pose.pressure.w;
		float first = 2;
		int found = -1;
		if ( d.available() && threat( p, pose ) && !inhibited( loss ) ) {
			for ( auto k : { Elbow, Proximal, Distal, Wrist } ) {
				auto a = armSite( target, previous, k );
				auto b = armSite( target, player, k );
				for ( unsigned id = 0; id < std::size( probes ); id++ ) {
					auto offset = contact( last, id ) - a.xyz;
					auto change = ( contact( f, id ) - b.xyz ) - offset;
					auto u = applause::relativeEntry( offset, change, b.w + probes[id].radiusCm, 0.f );
					if ( u < first ) {
						first = u;
						found = int( k );
					}
				}
			}
		}
		if ( first <= 1.f ) {
			check( strike && found >= 0 && d.accept( first ) );
			check( !d.accept( first ) && !d.available() );
			check( std::abs( d.stopPhase() - ( p - ( 1.f - first ) / ticks ) ) < 1.e-6f );
			station = found;
			count++;
		}
		previous = player;
		last = f;
	}
	check( strike ? count == 1 && d.struck() : count == 0 && !d.struck() );
	if ( strike )
		check( station == ( index ? Distal : Proximal ) );
	if ( !strike )
		check( remaining < -.35f );
	const auto digest = d.digest();
	d.advance( 0, 1.f, {}, target, false );
	check( d.digest() == digest );
	d.advance( tick, .01f, {}, target, false );
	check( !d.struck() && !d.available() );
}

void wound() {
	Injuries symptoms{};
	symptoms[OpenHand].disabled = true;
	symptoms[OpenHand].advance( tick );
	check( !inhibited( symptoms ) );
	symptoms[OpenHand] = { .integrityLoss = 1, .disabled = true, .detached = true };
	symptoms[OpenHand].advance( tick );
	auto a = wounded( {}, symptoms );
	check( a.strain.x > 0.f && a.strain.x < .5f && a.strain.y == 0 );
	symptoms[LeadElbow] = { .integrityLoss = 1, .disabled = true, .detached = true };
	check( inhibited( symptoms ) );
	check( carrier( Needle, symptoms ) == LeadElbow );
	check( carrier( LeadHand, symptoms ) == LeadElbow );
	check( carrier( OpenHand, symptoms ) == OpenHand );
	symptoms[Needle] = { .integrityLoss = 1, .disabled = true, .detached = true };
	check( carrier( Needle, symptoms ) == Needle );
	for ( int j = 0; j < 36; j++ )
		symptoms[LeadElbow].advance( tick );
	auto b = wounded( {}, symptoms );
	check( b.strain.y > .99f && !threat( .615f, b ) );
	auto fresh = joints( {}, .62f );
	auto hurt = joints( b, .62f );
	check( simd_distance( tip( fresh ), tip( hurt ) ) > 100.f );
	symptoms = {};
	symptoms[Rose] = { .integrityLoss = 1, .disabled = true, .detached = true };
	check( carrier( Thorn, symptoms ) == Rose );
	check( carrier( Stalk, symptoms ) == Rose );
	symptoms[Thorn].inhibition = 1;
	auto glass = joints( wounded( {}, symptoms ), .62f );
	check( simd_distance( site( fresh, Thorn, 80.f * Z ), site( glass, Thorn, 80.f * Z ) ) > 16.f );
	check( simd_distance( tip( fresh ), tip( glass ) ) < .01f );
	check( simd_distance( grasp( joints( {}, .31f ) ), grasp( joints( {}, 1.31f ) ) ) > 38.f );
	symptoms = {};
	symptoms[RightCalf].inhibition = 1.f;
	const auto right = joints( wounded( {}, symptoms ), 0.f );
	symptoms[RightCalf].inhibition = 0.f;
	symptoms[LeftCalf].inhibition = 1.f;
	const auto left = joints( wounded( {}, symptoms ), 0.f );
	check( site( left, Seat, {} ).y - site( right, Seat, {} ).y > 19.f );
	symptoms[RightCalf].inhibition = 1.f;
	const auto both = joints( wounded( {}, symptoms ), 0.f );
	check( site( both, Seat, {} ).z < site( joints( {}, 0.f ), Seat, {} ).z - 10.f );
}

// Losing a motor during the raised pose once sent the wrist directly
// through the socket. Keep the angular step bounded during the collapse.
void onset() {
	Injuries limb{};
	constexpr int first = 306;
	limb[LeadArm] = { .integrityLoss = 1, .disabled = true };
	auto last = joints( {}, float( first ) / ticks );
	for ( int i = 1; i <= 85; i++ ) {
		limb[LeadArm].advance( tick );
		const auto pose = wounded( {}, limb );
		const auto f = joints( pose, float( first + i ) / ticks );
		check( inhibited( limb ) );
		coupled( f );
		for ( auto k : { LeadArm, LeadElbow, LeadHand } ) {
			float q = std::abs( simd_dot( last.link[k].rotation, f.link[k].rotation ) );
			check( q > .996f );
		}
		last = f;
	}
}
void boundedReturn() {
	float last = 0.f;
	for ( int j = 0; j <= 65536; ++j ) {
		const float t = std::lerp( -.013f, .119f, float( j ) / 65536 );
		const float drive = beat( t, -.013f, .119f, .138f, .582f );
		check( drive >= last && drive <= 1.f );
		last = drive;
	}
	check( last == 1.f );
	BodyLoad invalidLoad{};
	invalidLoad.pressure.w = std::nextafter( 1.f, 2.f );
	invalid( [&] { (void)joints( invalidLoad, .622730374f ); } );
}
} // namespace
int main() {
	try {
		validate();
		boundedReturn();
		bindings();
		wound();
		onset();
		for ( int repeat : { 0, 1 } )
			for ( auto kind : { Stationary, Dodge, Broken, Blind, Release } )
				call( repeat, kind );
	} catch ( const std::exception& ex ) {
		std::fprintf( stderr, "%s\n", ex.what() );
		return 1;
	}
	return 0;
}
