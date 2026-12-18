#include "Game/Physics/ContactExchange.hpp"
#include <stdexcept>
#include <cstdio>
#include <limits>
using namespace orra;
namespace X = orra::physics::exchange;
namespace {
struct Recorder {
	unsigned pairs = 0, sites = 0;
	double received = 0, selected = 0;
	void update( const X::Batch& b ) {
		++pairs;
		sites += unsigned( b.rows.size() );
		if ( b.payment )
			received += b.payment->dissipatedJ;
		for ( const auto& w : b.rows )
			if ( w.a.allocated )
				selected += w.a.allocated->dissipatedJ;
	}
};
void require( bool b, const char* m ) {
	if ( !b )
		throw std::runtime_error( m );
}
} // namespace
int main() {
	using namespace X;
	Observation first{};
	first.tick = 95;
	first.a.owner = UINT32_MAX;
	first.a.generation = 43;
	first.a.feature = 3;
	first.b.owner = uint64_t( 1 ) << 49;
	first.b.generation = 11;
	first.b.feature = 120;
	first.phase = Phase::First;
	first.fraction = .35;
	first.normal = { 0, 0, 1 };
	first.pointCm = { 12, 39, 120 };
	first.a.chart = Chart{ 2, 7, { .5f, 4.f } };
	first.a.material = Uuid{ { 1, 2, 3, 4 } };
	first.b.localCm = V3{ 33, 99, 27 };
	Recorder r;
	std::array rows{ first, first };
	rows[1].ordinal = 1;
	rows[1].a.chart = Chart{ 2, UINT32_MAX, { .76f, 4.5f }, Triangle{ { 8, 9, 10 }, { .25f, .25f, .5f } } };
	Batch b{ rows, std::nullopt, Source::Cloth, 1 };
	require( publish( b, r ) && r.received == 0 && r.selected == 0, "Unpaid geometry" );
	auto funded = rows;
	for ( auto& row : funded ) {
		row.relativeBeforeMps = V3{ 1, 0, -2 };
		row.relativeAfterMps = V3{ .8f, 0, 0 };
		row.impulse = Impulse{ 5., V3{ -.5f, 0, 0 } };
	}
	funded[0].a.allocated = Settlement{ .5, .125 };
	funded[0].a.areaCm2 = .012;
	funded[1].b.allocated = Settlement{ .25, .125 };
	Batch paid{ funded, Settlement{ 1., .25 }, Source::Rigid, 33 };
	require( publish( paid, r ) && r.received == 1. && r.selected == .5 && r.sites == 4, "Settled pair" );
	unsigned blocked = 0;
	const auto nan = std::numeric_limits<double>::quiet_NaN();
	auto rejected = [&]( auto alter ) {
		auto edit = funded;
		auto batch = paid;
		batch.rows = edit;
		alter( batch, edit );
		require( !publish( batch, r ) && r.pairs == 2 && r.received == 1., "Invalid batch published" );
		++blocked;
	};
	rejected( []( auto&, auto& w ) { w[0].impulse = Impulse{}; } ); // a second, loaded row cannot fund this one
	rejected( []( auto&, auto& w ) { w[1].impulse->tangentNs = {}; } );
	rejected( []( auto& p, auto& ) { p.payment.reset(); } );
	rejected( []( auto& p, auto& ) { p.payment->slidingJ = .249; } );
	rejected( []( auto& p, auto& ) { p.payment->slidingJ = .80; } );
	rejected( []( auto& p, auto& ) { p.payment->dissipatedJ = .66; } );
	rejected( []( auto&, auto& w ) { w[1].a.allocated = Settlement{ .30, 0. }; } );
	rejected( []( auto&, auto& w ) { w[1].b.allocated->dissipatedJ = -1; } );
	rejected( []( auto&, auto& w ) { w[0].a.areaCm2 = 0.; } );
	rejected( [&]( auto&, auto& w ) { w[0].a.areaCm2 = nan; } );
	rejected( []( auto&, auto& w ) { w[0].a.areaCm2 = std::numeric_limits<double>::infinity(); } );
	rejected( []( auto&, auto& w ) { w[0].impulse->tangentNs.z = 1.f; } );
	rejected( []( auto&, auto& w ) { w[0].impulse->normalNs = -.125; } );
	rejected( []( auto&, auto& w ) { w[0].impulse.reset(); } );
	rejected( []( auto&, auto& w ) { w[0].a.material = Uuid{}; } );
	rejected( []( auto&, auto& w ) { w[1].a.chart->triangle.reset(); } );
	rejected( []( auto&, auto& w ) { w[1].a.chart->triangle->barycentric.z = 1.f; } );
	rejected( []( auto&, auto& w ) { w[1].a.chart->triangle->sites[2] = 8; } );
	rejected( [&]( auto&, auto& w ) { w[1].relativeBeforeMps->y = float( nan ); } );
	rejected( []( auto&, auto& w ) { w[1].normal = {}; } );
	rejected( []( auto&, auto& w ) { w[1].b.owner += 1; } );
	rejected( []( auto&, auto& w ) { w[1].a.generation += 1; } );
	rejected( []( auto&, auto& w ) { w[1].ordinal = 0; } );
	rejected( []( auto&, auto& w ) { w[1].fraction = .34; } );
	rejected( []( auto&, auto& w ) { w[1].fraction = 1.002; } );
	rejected( []( auto&, auto& w ) { w[1].tick--; } );
	rejected( []( auto&, auto& w ) { w[1].pair++; } );
	rejected( []( auto& b, auto& ) { b.source = Source::Unknown; } );
	rejected( []( auto& b, auto& ) { b.producer = 0; } );
	rejected( []( auto& b, auto& ) { b.rows = {}; } );
	printf( "Contact observers %u complete %u sites %u rejected %.6f J pair %.6f J A allocated\n", r.pairs,
			r.sites, blocked, r.received, r.selected );
}
