#include "Game/Combat/WallPatch.hpp"
#include "Game/Combat/Arrest.hpp"
#include "Game/Combat/Recoil.hpp"
#include <cstdio>
#include <stdexcept>
using namespace orra;
namespace {
using namespace orra::combat;
using namespace orra::physics::travel;
using Tri = std::array<V3, 3>;

void check( bool a, const char* why ) {
	if ( !a )
		throw std::logic_error( why );
}
Stop collision( V3 offset = {} ) {
	Stop r;
	r.face = { offset + V3{ -30, -5, -1 }, offset + V3{ 0, 4, 8 }, V3{ 1, 0, 0 }, 0, 0, 0, 2, 28, 171 };
	r.surface = 55;
	r.face.material = physics::Material::Limestone;
	r.axisPointCm = offset;
	r.zMinCm = offset.z;
	r.zMaxCm = offset.z + 8.f;
	r.centreCm = offset + V3{ 28, 0, -16 };
	r.relativeBeforeMps = V3{ -4, 0, 0 };
	r.relativeAfterMps = V3{ -2, 0, 0 };
	r.axisFraction = .5;
	r.massKg = 60;
	r.normalNs = 120;
	r.removedJ = 360;
	return r;
}
Tri sheet( float x, V3 o = {} ) {
	return { o + V3{ x, 0, 0 }, o + V3{ x, 0, 4 }, o + V3{ x, 4, 0 } };
}
void geometry() {
	for ( auto shift : { V3{}, V3{ 45300, -23410, 77 }, V3{ -553400, 110021, 40 } } ) {
		auto wall = collision( shift );
		const Tri from = sheet( 1, shift ), full = sheet( -1, shift );
		const auto p = wallPatch( wall, from, full );
		check( p.areaCm2 == 8 && std::abs( p.crossing - .25 ) < 1.e-9 && p.pointCm.x == shift.x &&
				   simd_distance( p.weights, V3{ 1.f / 3, 1.f / 3, 1.f / 3 } ) < .0001f,
			   "Wrong accepted crossing" );
		check( wallPatch( wall, from, sheet( 0, shift ) ).areaCm2 == 8, "Approaching flush face missed" );
		check( wallPatch( wall, full, from ).areaCm2 == 0, "Leaving wall" );
		check( wallPatch( wall, full, full ).areaCm2 == 0, "Prior overlap" );
		check( wallPatch( wall, from, from ).areaCm2 == 0, "Unreached cylinder" );
		auto face = full;
		face[0].x = shift.x + 1;
		check( wallPatch( wall, from, face ).areaCm2 == 6, "Projected footprint or newly engaged fraction" );
		wall.face.highCm.y = shift.y + 2;
		check( wallPatch( wall, from, full ).areaCm2 == 6, "End of finite wall extended" );
		wall.zMaxCm = shift.z + 2;
		check( wallPatch( wall, from, full ).areaCm2 == 4, "Height ignored" );
		wall.face.highCm.y = shift.y;
		check( wallPatch( wall, from, full ).areaCm2 == 0, "Edge tangency" );
		wall = collision( shift );
		const V3 mid = ( full[1] + full[2] ) * .5f, old = ( from[1] + from[2] ) * .5f;
		auto a = wallPatch( wall, Tri{ from[0], from[1], old }, Tri{ full[0], full[1], mid } );
		auto b = wallPatch( wall, Tri{ from[0], old, from[2] }, Tri{ full[0], mid, full[2] } );
		check( a.areaCm2 + b.areaCm2 == p.areaCm2, "Tessellation changed area" );
	}
}
void traveling() {
	auto wall = collision();
	const auto from = sheet( 1, V3{ 0, 4, 0 } ), into = sheet( -1 );
	// At half the approach the surface spans [2,6]. Only [2,4] enters
	// the wall. The fraction inside at the stop itself is 100%.
	auto p = wallPatch( wall, from, into );
	check( p.areaCm2 == 6 && p.pointCm.y > 2 && p.pointCm.y < 4, "Used final silhouette for a moving edge" );
	p = wallPatch( wall, into, from );
	check( !p.areaCm2, "Credited departure" );
	p = wallPatch( wall, sheet( 1 ), sheet( -1, V3{ 0, 4, 0 } ) );
	check( p.areaCm2 == 6, "Missed a contact sliding off the edge" );
	// Both leave over the top before their material reaches the wall.
	p = wallPatch( wall, sheet( 1, V3{ 0, 0, 16 } ), sheet( -1 ) );
	check( !p.areaCm2, "Material entered through the top" );
	// Nonuniform motion parallel to the plane, still linear in time.
	auto moving = into;
	moving[2].y = 8;
	wall.face.highCm.y = 6;
	p = wallPatch( wall, sheet( 1 ), moving );
	check( p.areaCm2 == 12, "Sideways stretch changed the impact footprint" );
}
void secondary() {
	using namespace orra::impact;
	Registry world;
	auto actor = world.create();
	check( world.bind( nell, actor ), "Test recipient binding" );
	attachContact( world, actor, nell );
	const auto history = ArrestBinding::read( world, nell );
	const auto face = bodyFace( anatomy::Thorax, 7, sheet( 0 ), sheet( 1 ), sheet( -1 ) );
	// Keep exactly the same body motion and locations in the empty control.
	Stops stops{};
	stops.interval = 1;
	const auto run = [&]( auto& sequence, const auto& stop, const auto& faces ) {
		return sequence.settle( world, history, stop, 0, faces );
	};
	std::array hit{ face };
	Arrests sequence;
	check( !run( sequence, stops, hit ).loaded(), "Open space caused a second contact" );
	stops.interval = 2;
	stops.axes[0] = collision();
	stops.count = 1;
	auto bill = run( sequence, stops, hit );
	check( bill.loaded() && bill.consistent() && bill.bodyJ > 0 && bill.bodyJ < 360 && bill.supportJ > 0 &&
			   bill.recoveredJ > 0 && bill.areaCm2 == 8 && bill.unassignedJ > 0,
		   "No partition at a fitted meeting" );
	check( !run( sequence, stops, hit ).loaded(), "Stop replay" );
	const auto h = bill.hit( 71 );
	check( h.valid() && h.external.appliedToRecipient && h.site.part == anatomy::Thorax &&
			   h.external.recipientJ == float( bill.bodyJ ),
		   "Wrong material work or second kick" );
	Injuries player;
	Events e;
	auto record = e.apply( player, h, anatomy::tissue( h.site.part ) );
	check( record && record->response.outcome.lost > 0 && e.size() == 1, "No secondary local loss" );
	check( !e.apply( player, h, anatomy::tissue( h.site.part ) ), "Duplicated health event" );
	check( !simd_length_squared( Recoil{}.transport( e, nell, 60, Footing::Grounded ).impulseNs ),
		   "Second impulse from the already solved wall" );
	std::printf( "Wall %.6fJ body %.6f support %.6f recoverable %.6f unassigned %.6f charge %u\n",
				 bill.removedJ, bill.bodyJ, bill.supportJ, bill.recoveredJ, bill.unassignedJ,
				 record->response.outcome.lost );
	// A chart identity cannot amplify work. The same area split into
	// smaller triangles has the same pressure history.
	auto a = face, b = face;
	b.feature++;
	for ( auto field : { &ArrestFace::bind, &ArrestFace::from, &ArrestFace::to } ) {
		const auto& tri = face.*field;
		( a.*field )[2] = ( b.*field )[1] = ( tri[1] + tri[2] ) * .5f;
	}
	stops.interval++;
	auto split = run( sequence, stops, std::array{ a, b } );
	check( split.consistent() && split.areaCm2 == 8 && std::abs( bill.bodyJ - split.bodyJ ) < 1.e-8 &&
			   bill.hit( 1 ).external.recipientJ == split.hit( 2 ).external.recipientJ,
		   "Extra work at a tessellation seam" );
	// Retessellating one of two loaded sites must not move the
	// injury to a different part. The second site has an area between
	// either half of the first triangle and its original total.
	auto rival = bodyFace( anatomy::ForearmR, 31, sheet( 0 ), sheet( 1 ), sheet( -1 ) );
	for ( auto field : { &ArrestFace::bind, &ArrestFace::from, &ArrestFace::to } ) {
		auto& tri = rival.*field;
		for ( auto& p : tri )
			p.y = p.y * .75f - 4.f;
	}
	stops.interval++;
	auto coarse = run( sequence, stops, std::array{ rival, face } );
	stops.interval++;
	auto fine = run( sequence, stops, std::array{ b, rival, a } );
	std::printf( "Mixed surface dominant sites %u %u patch %.6f %.6f cm2\n",
				 unsigned( coarse.transfer.site.part ), unsigned( fine.transfer.site.part ),
				 coarse.transfer.patchAreaCm2, fine.transfer.patchAreaCm2 );
	check( coarse.transfer.site.part == anatomy::Thorax &&
			   fine.transfer.site.part == coarse.transfer.site.part &&
			   coarse.transfer.recipientJ == fine.transfer.recipientJ &&
			   fine.transfer.patchAreaCm2 == coarse.transfer.patchAreaCm2 &&
			   std::abs( coarse.bodyJ - fine.bodyJ ) < 1.e-7,
		   "Splitting one panel reassigned a separate contact" );
	stops.interval++;
	auto duplicates = run( sequence, stops, std::array{ face, face } );
	check( duplicates.bodyJ == bill.bodyJ && duplicates.areaCm2 == bill.areaCm2,
		   "Repeated index amplified loss" );
	const auto old = stops;
	for ( int i = 0; i < 8; ++i ) {
		auto w = old;
		w.interval += 1 + i;
		auto f = face;
		switch ( i ) {
			case 0:
				w.axes[0].face.material = physics::Material::None;
				break;
			case 1:
				w.axes[0].relativeBeforeMps.x = 0;
				break;
			case 2:
				f.from = f.to;
				break;
			case 3:
				f.to = f.from;
				break;
			case 4:
				f.bind[2] = f.bind[0];
				break;
			case 5:
				w.axes[0].axisFraction = 0;
				break;
			case 6:
				w.axes[0].removedJ = 0;
				break;
			case 7:
				w.axes[0].normalNs = 0;
				break;
		}
		const auto no = run( sequence, w, std::array{ f } );
		check( !no.hit( 71 ).serial && !no.bodyJ, "Unmeasured work reached a material" );
	}
	check( !run( sequence, old, hit ).loaded(), "Old history accepted" );
	stops.interval += 10;
	check( world.replace( actor, ContactBody{ nell } ), "Same identity replacement" );
	check( !run( sequence, stops, hit ).loaded(), "Retired receiver received an old wall stop" );
}
void controls() {
	const auto in = sheet( 1 ), out = sheet( -1 );
	for ( int i = 0; i < 10; ++i ) {
		auto wall = collision();
		switch ( i ) {
			case 0:
				wall.axisFraction = 0;
				break;
			case 1:
				wall.normalNs = 0;
				break;
			case 2:
				wall.surface = 0;
				break;
			case 3:
				wall.removedJ = NAN;
				break;
			case 4:
				wall.relativeBeforeMps.x = 0;
				break;
			case 5:
				wall.relativeAfterMps.x = -4;
				break;
			case 6:
				wall.relativeBeforeMps.x = 3;
				break;
			case 7:
				wall.face.normal.x = -1;
				break;
			case 8:
				wall.axisPointCm.x = -30;
				break;
			case 9:
				wall.removedJ += 12;
				break;
		}
		check( !wallPatch( wall, in, out ).areaCm2, "Unconfirmed plane paid a patch" );
	}
}
} // namespace
int main() {
	geometry();
	controls();
	traveling();
	secondary();
	std::puts( "WallPatchTest passed" );
}
