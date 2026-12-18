#include "Game/Combat/FabricContact.hpp"
#include <cstdio>
#include <stdexcept>

namespace {
using namespace orra;
namespace f = fabric;
namespace ex = physics::exchange;
constexpr double dt = 1. / 120.;
constexpr f::Binding garment{ 177, 1 }, loose{ 757, 3 };
constexpr f::Pair ticket{ 1234, 12, 7 };
constexpr f::Coupling damped{ .35, .5 };
constexpr V3 Z{ 0, 0, 1 };
void expect( bool good, const char* why ) {
	if ( !good )
		throw std::runtime_error( why );
}
double energy( float inv, V3 v ) {
	return simd_dot( v, v ) / double( 2 * inv );
}
struct Fixture {
	DressStudy s{};
	weave::Loom loom{};
	f::Wear marks{ garment };
	Fixture( weave::Material stof = weave::Broadcloth, bool fixed = false ) {
		auto& p = s.panel;
		s.cut[0] = { DressStudy::Fan, stof, 3, 2, 0, 0, 1, 1, 0, 0, 7 };
		for ( unsigned k = 0; k < 6; ++k ) {
			weave::Guide g{};
			g.fabric = stof;
			g.freeM = fixed && k == 0 ? 0.f : .03f;
			g.normal = Z;
			g.areaM2 = .0025f;
			g.follow = 18;
			g.restCm = { float( 5 * ( k % 3 ) ), float( 5 * ( k / 3 ) ), 0 };
			p.guide.push_back( g );
		}
		p.link( 0, 1, weave::Axis::Stitch );
		p.link( 4, 5, weave::Axis::Stitch );
		p.finish();
		loom.prepare( p );
		loom.initialized = true;
		for ( unsigned i = 0; i < 6; ++i ) {
			loom.mark[i].point = p.guide[i].restCm * .01f;
			loom.mark[i].inverseKg = p.guide[i].inverseKg;
		}
		loom.mark[1].point.x = .056f;
		loom.pull[0] = { -1.e-6f, .05f };
	}
	f::Mover pad( float speed = -6.f ) {
		// The contact at half-step lies exactly over a free patch.
		V3 velocity{ speed, 0, 6 };
		return { loose, 88, velocity * float( -50 * dt ), velocity, 5.f, .20f };
	}
	auto at( f::Mover& b, f::Coupling loss = damped, f::Pair key = ticket ) {
		return f::touch( s, loom, marks, garment, 0, Z, b, loss, key, dt );
	}
};
void run() {
	// A tangency, a resting overlap and motion that carries the
	// garment with the other body are not new dissipative contacts.
	for ( int i = 0; i < 8; ++i ) {
		Fixture a( weave::Broadcloth, i == 6 );
		auto b = a.pad();
		auto& k = a.loom.mark[0];
		if ( i == 0 )
			b.centreCm.y += 10.f;
		if ( i == 1 )
			b.centreCm.z = .05f;
		if ( i == 2 )
			b.velocityMps.z = -3;
		if ( i == 3 )
			b.velocityMps.z = 0;
		if ( i == 4 )
			k.speed = b.velocityMps;
		if ( i == 5 )
			k.baseSpeed = b.velocityMps;
		if ( i == 7 )
			b.centreCm.z -= 9.f;
		const auto old = b.velocityMps;
		const auto initial = k.speed;
		auto result = a.at( b );
		expect( !result && a.marks.allocatedJ() == 0 && simd_all( k.speed == initial ) &&
					simd_all( old == b.velocityMps ),
				"A separated, initial, tangent, late or pinned patch paid" );
	}
	for ( auto cloth : { weave::Broadcloth, weave::Taffeta } )
		for ( float slide : { -6.f, 0.f, 6.f } )
			for ( float wet : { .5f, 1.f } )
				for ( auto loss : { damped, f::Coupling{ 1., 0. } } ) {
					Fixture a( cloth );
					auto b = a.pad( slide );
					auto& k = a.loom.mark[0];
					k.inverseKg *= wet;
					const V3 before = b.velocityMps;
					const double initial = energy( b.inverseKg, before );
					const auto row = a.at( b, loss );
					expect( row.has_value(), "No finite free contact" );
					const auto& q = *row;
					expect( q.impulse && q.relativeBeforeMps && q.relativeAfterMps && q.a.areaCm2 &&
								q.a.allocated && std::abs( *q.a.areaCm2 - .04 * 3.141592653589793 ) < 1.e-7 &&
								std::abs( q.fraction - .5 ) < 1.e-6 && q.a.chart && q.a.chart->site == 0 &&
								q.a.chart->cut == 1,
							"Lost mobile surface, time or footprint" );
					const auto diff = k.speed / k.inverseKg + ( b.velocityMps - before ) / b.inverseKg;
					const double delivered =
						initial - energy( b.inverseKg, b.velocityMps ) - energy( k.inverseKg, k.speed );
					expect( simd_length( diff ) < 2.e-7 &&
								std::abs( delivered - q.a.allocated->dissipatedJ ) < 2.e-6 &&
								std::abs( a.marks.allocatedJ() - q.a.allocated->dissipatedJ ) < 1.e-8 &&
								std::abs( q.relativeAfterMps->z - 6. * loss.restitution ) < 1.e-5 &&
								!a.marks.edge( 1 ).open(),
							"Momentum, rebound or work not conserved" );
					if ( loss.restitution == 1. )
						expect( !a.marks.spentJ(), "Elastic contact charged loss" );
					else if ( slide < 0 )
						expect( a.marks.spentJ() > 0, "Paid tension missed" );
					else
						expect( !a.marks.spentJ(), "Pressure or shortening charged a tear" );
					auto copy = a.pad( slide );
					const auto speed = k.speed;
					expect( !a.at( copy, loss ) && simd_all( speed == k.speed ) &&
								simd_all( copy.velocityMps == before ),
							"Duplicate pair replayed impulse" );
				}
	Fixture a;
	auto b = a.pad();
	const auto row = a.at( b );
	std::printf(
		"Cloth settle %.8f Ns slide %.8f Ns area %.8f cm2 paid %.8f J restricted %.8f J other %.8f J\n",
		row->impulse->normalNs, simd_length( row->impulse->tangentNs ), *row->a.areaCm2,
		double( a.marks.allocatedJ() ), double( a.marks.spentJ() ), double( a.marks.remainderJ() ) );
}
} // namespace
int main() {
	try {
		run();
		std::puts( "FabricContactTest passed" );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "FabricContactTest failed %s\n", e.what() );
		return 1;
	}
}
