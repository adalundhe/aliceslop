// A signed in-game plane is the only authority. A raised hand, a boot,
// a panel and the support use separate work accounts at the same crossing.
#include "Game/Combat/ArrestSurface.hpp"
#include "Game/Combat/Recoil.hpp"
#include <cstdio>
#include <stdexcept>
using namespace orra;
namespace {
using namespace combat;
using namespace physics::travel;
using namespace impact;
void check( bool ok, const char* message ) {
	if ( !ok )
		throw std::logic_error( message );
}
// The real index, posed points and region iteration. Backing root X at
// 28. The wide plate at Z=18..22 crosses only during the axis step.
struct Skin {
	SurfaceIndex index;
	std::array<ReceivingSkin::Face, 1> faces{ { { { 0, 1, 2 }, 17, anatomy::Thorax } } };
	std::array<V3, 3> bindPoints{ { V3{ -29, 0, 18 }, V3{ -29, 0, 22 }, V3{ -29, 4, 18 } } };
	V3 bind( unsigned k ) const { return bindPoints.at( k ); }
	V3 at( unsigned k, const ReceivingPose& p ) const { return bind( k ) + V3{ p.key, 0, 0 }; }
	auto clusterBounds( const SurfaceIndex::Cluster&, const ReceivingPose& p ) const {
		return std::pair{ at( 0, p ), V3{ -29 + p.key, 4, 22 } };
	}
	explicit Skin( uint8_t part ) {
		faces[0].site = part;
		index.nodes.push_back( { 0, 1, 1, 0 } );
		index.clusters.push_back( { 0, 0, 0, 3, part } );
	}
};
struct Station {
	Registry entities;
	Arrests arrests;
	ArrestSurface patches;
	Stops solver;
	ArrestBinding who;
	ReceivingPose from{}, to{};
	Station() {
		const auto e = entities.create();
		check( entities.bind( nell, e ), "address" );
		attachContact( entities, e, nell );
		who = ArrestBinding::read( entities, nell );
		solver.count = 1;
		auto& h = solver.axes[0];
		h.face = { { -27, -50, -2 }, { 0, 50, 160 }, { 1, 0, 0 }, 0, 0, 0, 2, 28, 164 };
		h.face.material = physics::Material::Limestone;
		h.surface = 41;
		h.axisPointCm = { 0, 0, 16 };
		h.zMinCm = 16;
		h.zMaxCm = 160;
		h.centreCm = { 28, 0, 0 };
		// 2 cm of motion at 4.8 m/s before the stop half way in.
		h.axisFraction = .5;
		h.relativeBeforeMps = { -4.8f, 0, 0 };
		h.relativeAfterMps = { -2.4f, 0, 0 };
		h.massKg = 60;
		h.normalNs = 144.;
		h.removedJ = 518.4;
	}
	ArrestBill test( uint8_t part = anatomy::Thorax, V3 before = { 30, 0, 0 }, V3 now = { 28, 0, 0 },
					 float yaw = 0 ) {
		++solver.interval;
		Skin actor( part );
		return patches.inspect( entities, who, arrests, solver, 0, actor, { before, yaw, from },
								{ now, yaw, to } );
	}
};
void localWork() {
	Station s;
	const auto q = s.test();
	auto checkDose = [&]( float J, bool applied ) {
		auto h = q.hit( 13 );
		h.external.recipientJ = J;
		h.external.appliedToRecipient = applied;
		check( h.valid(), "Missing stop" );
		Injuries subject;
		Events received;
		const auto* e = received.apply( subject, h, anatomy::tissue( h.site.part ) );
		check( e && e->response.transfer.energyJ == J &&
				   simd_all( e->response.transfer.impulseNs == h.external.impulseNs ),
			   "Changed transfer to scale the response" );
		Recoil cursor;
		const auto root = cursor.transport( received, nell, 60, Footing::Grounded );
		check( simd_all( root.impulseNs == ( applied ? V3{} : h.external.impulseNs ) ),
			   "Movement payment changed" );
		return e->response;
	};
	const auto brush = checkDose( .13f, true );
	const auto serious = checkDose( 10.77f, true );
	const auto unsolvedMotion = checkDose( .13f, false );
	std::printf( "Same wall impulse %.2f Ns brush %.6f local %u loss hard %.6f local %u loss\n",
				 brush.transfer.normalNs, brush.local, brush.outcome.lost, serious.local,
				 serious.outcome.lost );
	check( brush.body == serious.body && brush.local < serious.local &&
			   brush.outcome.lost < serious.outcome.lost,
		   "Lost whole-body motion or material contrast" );
	check( unsolvedMotion.outcome.lost == brush.outcome.lost, "Motion consumer changed contact cost" );
	// No discontinuous flat point charge when a minuscule piece of the
	// body first qualifies beside a large rigid fitting. Shrink work
	// while keeping the exact same stop, angle and projected patch.
	auto possible = resources::CombatProfile::Standard.data;
	const float maxCost =
		brush.local * ( possible.localPoints + possible.bodyPoints ) + brush.strain * possible.strainPoints;
	check( brush.outcome.lost <= uint32_t( maxCost + .5f ), "Whole stop was charged against a local brush" );
}
void stop() {
	Station s;
	auto a = s.test();
	check( a.loaded() && a.consistent() && a.areaCm2 == 8 && a.hit( 1 ).valid(), "No fitted stop" );
	auto& hit = a.transfer;
	check( hit.contact.fraction == .25f && hit.contact.pointCm.x == 0 && hit.contact.pointCm.z > 18 &&
			   hit.contact.pointCm.z < 22 && hit.impulseNs.x == 144 && hit.contact.velocityMps.x == 4.8f,
		   "Incorrect plane or relative velocity" );
	for ( auto site : { anatomy::CuffL, anatomy::CuffR, anatomy::Carried } ) {
		auto b = s.test( site );
		check( b.consistent() && b.fittingJ > 0 && !b.bodyJ && !b.hit( 2 ).serial, "Hardware crossed as skin" );
	}
	s.to.key = 2;
	check( !s.test().loaded(), "End instead of fractional pose" );
	s.to.key = 0;
	check( !s.test( anatomy::Thorax, { 30, 0, 0 }, { 28, 0, 0 }, float( M_PI ) ).loaded(), "Ignored heading" );
	check( !s.test( anatomy::Thorax, { 30, 0, 0 }, { 29, 0, 0 } ).loaded(), "Changed resolved end" );
	check( !s.test( anatomy::Thorax, { 29, 0, 0 } ).loaded(), "Prior touch counted as fresh momentum" );
	auto& h = s.solver.axes[0];
	h.supportMps.x = -4.8f;
	check( !s.test().loaded(), "Borrowed stationary frame for a moving support" );
	h.supportMps = {};
	h.face.material = physics::Material::Wood;
	const auto b = s.test();
	check( b.consistent() && b.bodyJ < a.bodyJ && b.supportJ > a.supportJ &&
			   b.transfer.contact.fraction == .25f,
		   "Compliant neighbour had identical share" );
	h.relativeBeforeMps.y = h.relativeAfterMps.y = 12;
	auto c = s.test();
	check( c.consistent() && b.bodyJ == c.bodyJ && c.transfer.slidingJ == 0., "Unowned tangential work" );
	auto f = s.patches.faces()[0];
	f.layer = ContactLayer::Cloth;
	++s.solver.interval;
	auto shift = h.axisPointCm;
	for ( auto* q : { &f.from, &f.to } )
		for ( auto& v : *q )
			v += shift;
	auto textile = s.arrests.settle( s.entities, s.who, s.solver, 0, std::span( &f, 1 ) );
	check( textile.consistent() && textile.textileJ > 0 && !textile.bodyJ && !textile.hit( 81 ).serial,
		   "Textile pressure was charged as a wound" );
	std::printf( "Contact work estimates stone %.6f timber %.6f textile %.6f joules\n", a.bodyJ, b.bodyJ,
				 textile.textileJ );
}
} // namespace
int main() {
	try {
		stop();
		localWork();
		std::puts( "ArrestSurfaceTest passed" );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "ArrestSurfaceTest failed %s\n", e.what() );
		return 1;
	}
}
