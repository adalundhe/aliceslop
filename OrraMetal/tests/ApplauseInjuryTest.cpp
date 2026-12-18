#include "Game/Enemies/ApplauseSections.hpp"
#include "Game/Enemies/ApplauseSurface.hpp"
#include "Game/Enemies/ApplauseHunt.hpp"
#include <cstdio>

namespace {
using namespace orra;
using namespace orra::applause;
constexpr float dt = 1.f / 120.f;
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
template <class F> void reject( F f ) {
	try {
		f();
	} catch ( const std::invalid_argument& ) {
		return;
	}
	throw std::logic_error( "Missing hand source was accepted" );
}
void contact() {
	for ( unsigned slot = 0; slot <= 16; ++slot ) {
		const auto tissue = applause::anatomy( slot );
		const bool finger = slot < 14 && slot % 7 >= 1 && slot % 7 <= 5;
		check( tissue.valid() && tissue.detachable == finger, "Incorrect separable part" );
		impact::Hit h{ 1,
					   impact::nell,
					   21,
					   { impact::Object::Glass, impact::Action::Slice, .9f, { 2.2f, 1.5f } },
					   { {}, X, { 8, 2, 0 }, {}, .45f },
					   { {}, X, uint8_t( slot ) } };
		impact::Injuries record;
		bool blocked = false;
		for ( ; h.serial <= 10; ++h.serial ) {
			check( record.receive( h, tissue ).effective(), "Missed incoming impact" );
			const auto key = record.digest();
			check( !record.receive( h, tissue ).effective() && record.digest() == key, "Repeated event" );
			record.advance( dt );
			Aim aim{};
			bindInjury( aim, record );
			if ( !record.disabled() )
				continue;
			const int n = int( slot ) / 7, i = int( slot ) % 7 - 1;
			check( aim.disabled == ( 1u << slot ), "Wrong actuator disabled" );
			if ( n < 2 ) {
				check( canStrike( 1 - n, aim ) && canStrike( n, aim ) == finger, "Palm support" );
				if ( finger ) {
					check( !canStrikeDigit( n, i, aim ) && canStrikeDigit( n, ( i + 1 ) % 5, aim ),
						   "Ray support" );
					const auto bones = articulate( aim );
					for ( float material : { 0.f, 352.f, 353.f } ) {
						const V4 nail{ 3.f, float( 200 + 5 * n + i ), material, float( 1 + n ) };
						check( !canStrike( n, nail, bones ), "An inactive nail dealt damage" );
						check( ( separationDistance( nail, bones ) < 0 ) == bool( record.detached() ),
							   "Disability hid the wrong surface" );
					}
				}
			}
			if ( record.detached() ) {
				check( blocked && record.part( slot ).separation > 0 && record.part( slot ).separation < 1,
					   "No transition through disabled state" );
				++h.serial;
				check( !record.receive( h, tissue ).effective(), "Missing tissue still received damage" );
				break;
			}
			blocked = true;
		}
		check( blocked && bool( record.detached() ) == finger, "Unexpected endpoint" );
	}
}
impact::Injuries disabled( int slot ) {
	impact::Record s;
	auto& q = s.parts[slot];
	q.strain = .79f;
	q.shock = 1.f;
	q.disabled = true;
	return impact::Injuries( s );
}
uint64_t motor() {
	const V3 target{ 596.f, 18.f, 0.f };
	Aim a, b;
	PalmarDrive drive, reference;
	impact::Injuries injury;
	constexpr float t = .584f;
	for ( int i = -58; i <= 42; ++i ) {
		if ( !i )
			injury = disabled( 10 );
		injury.advance( dt );
		drive.advance( a, dt, t, false, target, false, 0, &injury );
		reference.advance( b, dt, t, false, target, false );
		if ( i < 0 )
			check( drive.digest() == reference.digest(), "Intact drive diverged" );
		for ( int j = 0; j < 5; ++j )
			check( simd_all( a.activation[j] == b.activation[j] ), "Other hand lost function" );
		if ( !i )
			check( !canStrikeDigit( 1, 2, a ) && a.activation[7].x > .9f, "Joint snapped on event" );
		if ( i == 10 )
			check( a.activation[7].x < .64f && a.activation[7].z > a.activation[7].x && a.withdrawal[1].z > .1f,
				   "Distal release or edge response lost" );
	}
	check( a.activation[7].x < .07f && a.activation[6].x > .6f && a.activation[6].x < .85f &&
			   a.activation[8].x > .6f && a.activation[8].x < .85f && a.activation[5].x > .95f &&
			   a.activation[9].x > .95f,
		   "Broken annular ray did not unload independently" );
	const auto key = drive.digest();
	a = {};
	drive = {};
	a.caught.x = .565f;
	constexpr float pin = .608f;
	for ( int j = 0; j < 17; ++j )
		drive.step( a, dt, pin, true, target, false );
	check( drive.deformation().pressure.x > .5f, "Press fixture has no load" );
	const auto point = [&] {
		return simd_mul( flight( 0, pin, true, a ), simd_make_float4( palm( 0 ), 1 ) ).xyz;
	};
	const auto before = point();
	injury = disabled( 6 );
	for ( int j = 0; j < 96; ++j ) {
		injury.advance( dt );
		drive.step( a, dt, pin, true, target, false, &injury );
		if ( j == 0 )
			check( !canStrike( 0, a ) && simd_distance( before, point() ) < 12.f, "Heel jumped on failure" );
	}
	check( drive.deformation().pressure.x < .01f && simd_distance( before, point() ) > 350.f &&
			   simd_distance( palm( 0 ), point() ) < 120.f,
		   "Failed heel still bore weight" );
	return key ^ drive.digest();
}
V3 posed( const Vertex& v, const Fingers& f, BodyLoad load ) {
	const int n = int( v.uv.w ) - 1;
	auto p = foldPoint( v.p.xyz, v.n.xyz, v.uv, v.c.w, n, f, false );
	p += palmLoad( p, p, n, load, f, false );
	return fingerPoint( p, v.uv, f, false );
}
void contactEligibility( const Vertex& v ) {
	const int n = int( v.uv.w ) - 1;
	ContactSkin skin;
	skin.samples[n].push_back( v );
	const auto f = articulate( {} );
	ContactSkin::Palm start{ matrix_identity_float4x4, f, {} }, end = start;
	start.frame.columns[3].x -= 20.f;
	GloveSites sites;
	sites.body.put( Receipt::Trunk, end.at( v, n ) + X, 4.f );
	const CatchZone zone( sites, {}, 0.f );
	for ( int state : { 0, 1, 2 } ) {
		end.pose.disabled = state ? 1u << part( v ) : 0;
		end.pose.detached = state == 2 ? end.pose.disabled : 0;
		const auto time = skin.sweep( n, start, end, zone, zone );
		const auto hold = skin.support( n, end, zone, -X, 0.f, dt );
		check( ( time < 1.f ) == ( state == 0 ) && ( hold > 0.f ) == ( state == 0 ),
			   "Incorrect sweep or support on disabled skin" );
	}
}
void pursuit() {
	for ( bool second : { false, true } ) {
		for ( int slot : { -1, 0, 6, 7, 13 } ) {
			Pursuit p;
			auto injury = slot < 0 ? impact::Injuries{} : disabled( slot );
			for ( int k = 0; k <= 342; ++k ) {
				const float t = k <= 240 ? .65f * k / 240.f : .65f + .35f * ( k - 240 ) / 102.f;
				injury.advance( dt );
				p.advance( 77, t, second, { 640, 0, 0 }, dt, 0, {}, nullptr, {}, &injury );
			}
			check( ( p.aim.caught.x > 0 ) == ( slot < 0 || slot >= 7 ) &&
					   ( p.aim.caught.y > 0 ) == ( slot < 7 ),
				   "Unexpected strike after loss of palm support" );
		}
	}
}
void sections() {
	Mesh m;
	appendSurface( m, headSource, false );
	const size_t start = m.indices.size();
	appendSurface( m, handSource, true );
	const size_t base = m.vertices.size(), end = m.indices.size();
	Vertex wrong{};
	wrong.uv = { -4.f, 200.f, 0.f, 1.f };
	reject( [&] { part( wrong ); } );
	unsigned parts = 0;
	for ( const auto& v : m.vertices )
		parts |= 1u << part( v );
	check( parts == 0x1ffff, "Missing receiving site" );
	reject( [&] { appendSections( m, end - 3 ); } );
	// A missing extensor channel fails after skin generation. The
	// import must still be safe to retry against the corrected source.
	for ( auto& v : m.vertices )
		if ( v.uv.z == 336.f )
			v.uv.z = 334.f;
	reject( [&] { appendSections( m, start ); } );
	for ( auto& v : m.vertices )
		if ( v.uv.z == 334.f )
			v.uv.z = 336.f;
	check( m.vertices.size() == base && m.indices.size() == end, "Failure altered the drawing" );
	appendSections( m, start );
	reject( [&] { appendSections( m, start ); } );
	Aim a;
	for ( auto& q : a.activation )
		q = V4{ .83f, .96f, .69f, .15f };
	a.sheet.fill( 235 );
	const auto whole = articulate( a );
	a.disabled = a.detached = 0x1f3e;
	const auto broken = articulate( a );
	const BodyLoad load{ { .7f, .9f, 0, 0 }, { .85f, .76f, 0, 0 } };
	using Point = std::array<float, 3>;
	const auto key = []( V4 p ) { return Point{ p.x, p.y, p.z }; };
	std::map<Point, V3> ring;
	uint32_t cuticles = 0, flaps = 0, edges[2]{}, slips[2]{};
	bool detects = false;
	for ( size_t i = base; i < m.vertices.size(); ++i ) {
		const auto& v = m.vertices[i];
		const int d = int( v.uv.y ) - 200;
		if ( v.uv.x < 0.f ) {
			const auto p = posed( v, broken, load );
			ring.emplace( key( v.p ), p );
			if ( v.p.w == 39.f )
				contactEligibility( v );
			auto original = v;
			original.uv.x = -v.uv.x;
			const int n = d / 5;
			const int owner = 7 * n + 1 + d % 5;
			check( part( original ) == owner && part( v ) == owner, "Wrong owner on signed boundary" );
			auto limited = whole;
			limited.disabled = 1u << owner;
			check( canStrike( n, v.uv, whole ) && !canStrike( n, v.uv, limited ) &&
					   !canStrike( n, original.uv, limited ) && separationDistance( v.uv, limited ) > 0,
				   "Disabled boundary ownership" );
			limited.detached = limited.disabled;
			check( !canStrike( n, v.uv, limited ) && separationDistance( v.uv, limited ) < 0 &&
					   separationDistance( original.uv, limited ) > 0,
				   "Separated boundary ownership" );
			limited.disabled = limited.detached = 1u << ( 7 * n + 1 + ( d + 1 ) % 5 );
			check( canStrike( n, v.uv, limited ) && separationDistance( v.uv, limited ) > 0,
				   "Adjacent injury took a live boundary" );
			for ( int candidate = 0; candidate < 10; ++candidate )
				check( ( digitDistance( v.uv, candidate ) > 0 ) == ( d == candidate ),
					   "Mixed piece ownership" );
			check( simd_all( posed( original, whole, load ) == p ), "Detached skin weight changed" );
			continue;
		}
		check( sectionCap( v.uv ) && separationDistance( v.uv, whole ) < 0.f &&
				   !canStrike( d / 5, v.uv, whole ) && !canStrike( d / 5, v.uv, broken ),
			   "Exposed inactive cap" );
		const bool loose = v.uv.z == 355.f;
		check( ( digitDistance( v.uv, d ) > 0 ) == loose && ( separationDistance( v.uv, broken ) > 0 ) != loose,
			   "Wrong cap side" );
		check( std::abs( simd_length_squared( v.n.xyz ) - 1.f ) < .0001f, "Cap normal" );
		if ( v.uv.x >= 1.5f ) {
			if ( v.p.w == 40.f ) {
				check( v.c.w == 336.f && d == 5, "Unbound extensor" );
				++slips[loose];
			}
			continue;
		}
		++edges[loose];
		const V3 p = posed( v, broken, load );
		check( simd_all( ring.at( key( v.p ) ) == p ), "Visible gap under fold and load" );
		auto wrong = v;
		wrong.c.w = 0.f;
		detects |= simd_distance( p, posed( wrong, broken, load ) ) > .1f;
	}
	check( detects && ring.size() == edges[0] && edges[0] == edges[1], "Missing shared moving edge" );
	for ( size_t k = start; k < end; k += 3 ) {
		const auto& v = m.vertices[m.indices[k]];
		if ( v.p.w != 39.f && v.p.w != 40.f )
			continue;
		const bool retained = separationDistance( v.uv, broken ) > 0;
		for ( size_t j = k; j < k + 3; ++j ) {
			const auto uv = m.vertices[m.indices[j]].uv;
			check( ( separationDistance( uv, broken ) > 0 ) == retained, "Skin triangle split off its cap" );
			if ( uv.z == 352.f || uv.z == 353.f ) {
				check( !retained, "Floating cuticle" );
				auto& mask = uv.z == 352.f ? cuticles : flaps;
				const auto bit = 1u << int( uv.y - 200 );
				if ( !( mask & bit ) )
					contactEligibility( m.vertices[m.indices[j]] );
				mask |= bit;
			}
		}
	}
	check( slips[0] == 3 && slips[1] == 3, "Exposed extensor left open" );
	check( cuticles == 1023u && std::popcount( flaps ) >= 5, "Distal layer coverage" );
	std::printf( "Last Applause %zu moving rim sites, %zu generated triangles, all 17 sites bound\n",
				 ring.size(), ( m.indices.size() - end ) / 3 );
}
} // namespace
int main() {
	contact();
	pursuit();
	check( motor() == motor(), "Injury replay" );
	sections();
}
