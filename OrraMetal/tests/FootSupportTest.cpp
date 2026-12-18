// The same material point can move legitimately in the air. Floor load
// requirements are independent of horizontal root speed.
#include "tests/FootSupport.hpp"
#include <cstdio>
#include <limits>
using namespace orra;
namespace {
using orra::test::FootSupport;
using orra::test::Tread;
void check( bool condition, const char* reason ) {
	if ( !condition )
		throw std::runtime_error( reason );
}
void rotation() {
	auto profile = []( float pitch ) {
		Tread t;
		float level = std::numeric_limits<float>::infinity();
		const float c = std::cos( pitch ), s = std::sin( pitch );
		for ( size_t i = 0; i < t.size(); ++i ) {
			const auto p = boot::tread[i];
			const float x = float( p.x ), z = float( p.z );
			t[i] = { c * x + s * z, p.left, c * z - s * x };
			level = std::min( level, t[i].z );
		}
		for ( auto& p : t )
			p.z += .095f - level;
		return t;
	};
	FootSupport rocker;
	rocker.observe( profile( -.001f ), 0.f );
	const auto arc = rocker.observe( profile( .0152f ), 0.f );
	check( arc.transferGapCm > .3f && arc.bridgeGapCm < .16f && arc.linked, "Rolling toe lost contact" );
	FootSupport leap;
	leap.observe( profile( -.08f ), 0.f );
	const auto cut = leap.observe( profile( .08f ), 0.f );
	check( !cut.linked && cut.bridgeGapCm > .16f, "Separated contact traces linked" );
}
void verify() {
	rotation();
	FootSupport track;
	Tread t{};
	int i = 0;
	for ( auto& p : t )
		p = V3{ float( i++ ), 2, .6f };
	t[0].z = .095f;
	t[1].z = .12f;
	auto a = track.observe( t, 0 );
	check( a.plant && a.lowest == 0 && !a.continuous, "Initial heel" );
	auto standing = track;
	t[0].z = .148f;
	t[1].z = .084f;
	a = track.observe( t, 0 );
	check( a.linked && a.lowest == 1 && a.pathCm == 0, "Rollover" );
	t[0].z = 2.f;
	t[0].x += 1.f;
	a = track.observe( t, 0 );
	check( a.linked && a.pathCm == 0, "Unloaded heel" );
	auto rolling = track;
	for ( auto& p : t )
		p.z += 8.f;
	a = track.observe( t, 0 );
	check( a.lift && !a.down, "Release" );
	for ( auto& p : t ) {
		p.x += 2.65f;
		p.z -= .46f;
	}
	a = track.observe( t, 0 );
	check( !a.down && !a.continuous && a.pathCm == 0 && a.driftCm == 0 &&
			   std::abs( a.travelCm - 2.65f ) < 1.e-4f,
		   "Airborne travel reported as slip" );
	t[1].z = 3.08f;
	a = track.observe( t, 3 );
	check( a.plant && !a.continuous && a.pathCm == 0, "New support datum" );
	auto skid = rolling.prior;
	for ( int n = 0; n < 4; ++n ) {
		for ( auto& p : skid )
			p.x += .03f;
		a = rolling.observe( skid, 0 );
	}
	check( a.linked && a.pathCm > .1f && a.driftCm < .1f, "Slow slide" );
	auto changed = standing.prior;
	changed.front().z = .42f;
	changed[1].z = .28f;
	changed.back().z = .095f;
	a = standing.observe( changed, 0 );
	check( a.continuous && !a.linked && a.transferGapCm > .41f, "Unpaired exchange" );
	changed.back().z = -.23f;
	a = standing.observe( changed, 0 );
	check( a.gapCm < -.22f && !a.linked, "Penetration hidden as a lift" );
	changed[5].x = std::numeric_limits<float>::quiet_NaN();
	bool failed = false;
	try {
		standing.observe( changed, 0 );
	} catch ( const std::domain_error& ) {
		failed = true;
	}
	check( failed, "Non-finite support passed" );
}
} // namespace
int main() {
	verify();
	std::puts( "Heel, roll, lift, recovery, replant, slow skid, missed transfer, penetration and invalid "
			   "geometry passed" );
}
