#include "Game/Physics/Marker.hpp"
#include "Game/Physics/Fracture.hpp"
#include "Game/Physics/Submission.hpp"
#include <cmath>
#include <cstdio>
#include <memory>
#include <set>

namespace {
using namespace orra;
using namespace orra::physics;
using Surface = std::span<const marker::Corner>;
using Point = std::array<float, 3>;
void check( bool pass, const char* failure ) {
	if ( !pass )
		throw std::logic_error( failure );
}

Surface surface( unsigned variant, unsigned i ) {
	const unsigned s = marker::slot( variant, i );
	const auto& t = marker::table();
	return { t.corners.data() + s * marker::stride, t.count.at( s ) };
}

bool shell( Surface mesh, V3 half ) {
	if ( mesh.empty() || mesh.size() % 3 || mesh.size() > marker::stride )
		return false;
	std::set<std::pair<Point, Point>> edges;
	float volume = 0;
	V3 low = half, high = -half;
	for ( size_t i = 0; i < mesh.size(); i += 3 ) {
		const auto p = mesh[i].p.xyz;
		const V3 n = simd_cross( mesh[i + 1].p.xyz - p, mesh[i + 2].p.xyz - p );
		if ( !( simd_length_squared( n ) > 1.e-8f ) )
			return false;
		volume += simd_dot( p, n ) / 6;
		for ( unsigned j = 0; j < 3; ++j ) {
			const auto& a = mesh[i + j];
			const auto& b = mesh[i + ( j + 1 ) % 3];
			low = simd_min( low, a.p.xyz );
			high = simd_max( high, a.p.xyz );
			if ( !std::isfinite( simd_reduce_add( a.p + a.n + a.tint ) ) || a.p.w != 1 || a.n.w ||
				 a.tint.w != 1 || simd_distance( a.n.xyz, simd_normalize( n ) ) > .0001f ||
				 simd_reduce_min( a.tint.xyz ) <= 0 ||
				 !edges.emplace( Point{ a.p.x, a.p.y, a.p.z }, Point{ b.p.x, b.p.y, b.p.z } ).second )
				return false;
		}
	}
	for ( const auto& [a, b] : edges )
		if ( !edges.contains( { b, a } ) )
			return false;
	return volume > 0 && simd_equal( low, -half ) && simd_equal( high, half );
}

// Check a joint on the actual triangles. A distant corner of the same
// box touching the plane cannot pass when its centre is unsupported.
bool touches( Surface mesh, V3 point, V3 outward ) {
	for ( size_t i = 0; i < mesh.size(); i += 3 ) {
		if ( simd_dot( outward, mesh[i].n.xyz ) < .9999f ||
			 std::abs( simd_dot( outward, mesh[i].p.xyz - point ) ) > .001f )
			continue;
		bool inside = true;
		for ( unsigned j = 0; j < 3; ++j ) {
			const V3 a = mesh[i + j].p.xyz, b = mesh[i + ( j + 1 ) % 3].p.xyz;
			inside &= simd_dot( outward, simd_cross( b - a, point - a ) ) >= -.001f;
		}
		if ( inside )
			return true;
	}
	return false;
}

bool enamel( Surface mesh ) {
	unsigned blue = 0, cream = 0, amber = 0, recess = 0;
	for ( const auto& v : mesh ) {
		if ( std::abs( v.n.y ) < .9f )
			continue;
		const unsigned side = v.n.y > 0 ? 1 : 2;
		blue |= v.tint.z > 5 * v.tint.x ? side : 0;
		cream |= simd_reduce_min( v.tint.xyz ) > 1 ? side : 0;
		amber |= v.tint.x > 1 && v.tint.z < .25f ? side : 0;
		recess |= std::abs( v.p.y ) < .8f ? side : 0;
	}
	return ( blue & cream & amber & recess ) == 3;
}

void markerFixture( unsigned variant, unsigned triangles ) {
	const auto& pattern = fracture::Street::pattern( variant );
	unsigned total = 0, glass = 0;
	for ( unsigned i = 0; i < pattern.count; ++i ) {
		const auto& piece = pattern.pieces[i];
		const auto mesh = surface( variant, i );
		if ( piece.material == Material::Glass ) {
			check( mesh.empty() && !marker::slot( variant, i ), "Glass received opaque replacement" );
			++glass;
			continue;
		}
		check( shell( mesh, piece.halfCm ), "Open, inverted or oversized marker" );
		check( !shell( mesh.first( mesh.size() - 3 ), piece.halfCm ), "Missing face accepted" );
		const auto start = marker::slot( variant, i ) * marker::stride;
		for ( size_t j = mesh.size(); j < marker::stride; ++j ) {
			const auto& pad = marker::table().corners.at( start + j );
			check( simd_equal( pad.p, mesh.back().p ) && simd_equal( pad.n, mesh.back().n ) &&
					   simd_equal( pad.tint, mesh.back().tint ),
				   "Padding can draw a stray triangle" );
		}
		if ( piece.material == Material::Chip ) {
			check( enamel( mesh ), "Missing blue or ochre on one face" );
			std::vector<marker::Corner> stripped( mesh.begin(), mesh.end() );
			for ( auto& v : stripped )
				if ( v.n.y < 0 )
					v.tint = V4{ 1, 1, 1, 1 };
			check( !enamel( stripped ), "Plain reverse went unnoticed" );
		}
		total += unsigned( mesh.size() / 3 );
	}
	check( total == triangles && total + 2 * glass <= 350, "Marker budget" );
	for ( unsigned i = 0; i < pattern.joints; ++i ) {
		const auto& join = pattern.seams[i];
		for ( unsigned j : { join.a, join.b } ) {
			const auto& piece = pattern.pieces[j];
			if ( piece.material == Material::Glass )
				continue;
			const auto mesh = surface( variant, j );
			const V3 point = join.centreCm - piece.centreCm, normal = j == join.a ? join.normal : -join.normal;
			check( touches( mesh, point, normal ) && !touches( mesh, point + .02f * normal, normal ),
				   "Visible profile left its support" );
		}
	}
	std::printf( "Marker %u, %u opaque faces, %u analytic panes, %u supported joins\n", variant, total, glass,
				 pattern.joints );
}

void detached() {
	const auto storage = std::make_unique<FractureWorld>();
	auto& world = *storage;
	world.stream( {}, {} );
	Collider plate{};
	for ( const auto& c : world.colliders() ) {
		const auto s = marker::slot( c.id );
		if ( c.material == Material::Glass )
			check( !s, "Pane became solid" );
		else {
			const auto* row = marker::members.at( s );
			check( row && row->data.substance == matterResource( c.material ).uuid &&
					   simd_equal( .5f * row->data.sizeCm, c.shape.halfCm ),
				   "Wrong mesh on streamed body" );
		}
		if ( c.material == Material::Chip && simd_length( c.positionCm ) < 1000 )
			plate = c;
	}
	const unsigned prior = marker::slot( plate.id );
	check( prior && marker::members[prior]->uuid == resources::BreakablePart::PorcelainMarkerChip7.uuid,
		   "Wrong porcelain display" );
	Submission history;
	ParticleInstance packet{};
	auto counts = history.write( { &packet, 1 }, {}, true, { &plate, 1 }, {}, {} );
	check( counts.opaque == 1 && packet.exposure.w == float( prior ) && !packet.prior.w,
		   "Seated chart did not reach submission" );
	const V3 n = simd_act( simd_quaternion( plate.rotation ), V3{ 0, -1, 0 } );
	const Collision impact{ 88,		  plate.id, plate.positionCm + plate.shape.halfCm.y * n, n, -6.f * n,
							12.f * n, .3f };
	const auto change = world.step( {}, { &impact, 1 }, FractureWorld::maxReleased );
	check( change.released.size() == 1 && change.released[0].id == plate.id &&
			   marker::slot( change.released[0].id ) == prior,
		   "Tablet identity lost on release" );
	for ( const auto& c : world.colliders() )
		check( c.id != plate.id, "Detached marker drawn twice" );
	counts = history.write( { &packet, 1 }, {}, false, {}, change.released, {} );
	check( counts.opaque == 1 && packet.exposure.w == float( prior ) && packet.prior.w,
		   "Discontinuous motion at fracture" );
	world.shift( V3{ 5000, -5000, 0 } );
	check( marker::slot( world.released()[0].id ) == prior, "Origin changed ornament" );
}
} // namespace
int main() {
	check( !marker::slot( 0ull ) && !marker::slot( 7ull << 60 ) && !marker::slot( 2, 0 ) &&
			   !marker::slot( 1, 11 ) && !marker::slot( 0, 16 ) &&
			   !marker::slot( ( 4ull << 60 ) | ( uint64_t( fracture::Street::addresses ) << 4 ) ),
		   "Foreign member accepted" );
	markerFixture( resources::Breakable::GlassMarker.data.variant, 328 );
	markerFixture( resources::Breakable::PorcelainMarker.data.variant, 348 );
	detached();
}
