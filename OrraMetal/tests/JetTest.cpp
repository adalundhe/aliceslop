#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/Submission.hpp"
#include "Game/Physics/WaterReceipts.hpp"
#include <array>
#include <cstdio>
#include <stdexcept>
#include <utility>
using namespace orra;
using namespace orra::physics;
namespace {
void require( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}

// The inventory of the channels, asked by the spray as the game asks it. It prices a launch at what the cell
// holds, and takes in a landing.
struct Keeper {
	mutable water::Receipts stock;
	mutable std::array<double, 2> landedNs{};
	liquids::Portion portion( uint64_t reach, int site, double m3 ) const {
		return std::as_const( stock ).portion( reach, site, m3 );
	}
	liquids::Portion operator()( uint64_t reach, int site, double m3 ) const {
		return portion( reach, site, m3 );
	}
	basin::Cohort reserveProvenance( uint64_t reach, int site, double m3 ) const {
		return std::as_const( stock ).reserveProvenance( reach, site, m3 );
	}
	water::Disposition operator()( const water::SettlementArrival& a ) const {
		landedNs[0] += a.relativeNs.x;
		landedNs[1] += a.relativeNs.y;
		return stock.admit( a );
	}
};
// Water that has warmed by a seventieth of a degree since it was poured. Every cell then has a density of its
// own, a little off the one its channel was filled at.
constexpr V3 low{ -450, -450, -200 }, high{ 450, 450, 0 };
struct Warmed {
	FluidBox basin = liquids::fill( 1, low, high, resources::LiquidMaterial::FreshWater, 293.15 );
	FluidWorld water;
	Keeper keeper;
	Warmed() {
		require( water.setWater( { &basin, 1 } ), "warm fixture" );
		keeper.stock.connect( water, 0. );
		keeper.stock.interval( 1., 293.15 );
		keeper.stock.thermal( water, []( const auto&, const auto&, const basin::Column& cell, const auto&,
										 double ) { return physics::gas::Demand{ 60. * cell.massKg(), 0. }; } );
		const float now = water.sample( {} ).densityKgM3;
		require( now < basin.densityKgM3 && now > basin.densityKgM3 - .01f,
				 "the water kept the density it was poured at" );
	}
	unsigned strike( Particles& f ) {
		water.drive( 872, V3{ 0, 0, 6 }, V3{ 0, 0, 3 }, 5 );
		return water.withExchanges( [&]( const FluidWorld::Exchange& e ) { keeper.stock.markOff( e ); },
									[&] {
										return water.drainSplashes(
											earth, [&]( const water::Splash& e ) { return f.admit( e ); },
											keeper );
									} );
	}
};

void exchange( FluidWorld a ) {
	Particles f;
	a.drive( 872, V3{ 0, 0, 6 }, 5 );
	a.step( earth );
	require( !a.balance().airborneKg && f.active().empty(), "quiet reach launched matter" );
	a.drive( 872, V3{ 0, 0, 3 }, 5, true );
	water::Cargo first;
	auto admit = [&]( const water::Splash& e ) {
		if ( !first.id )
			first = e.cargo;
		return f.admit( e );
	};
	const unsigned launches = a.drainSplashes( earth, admit );
	require( launches && launches == f.active().size() && !a.drainSplashes( earth, admit ),
			 "duplicate launch" );
	double kilograms = 0;
	const float contact = ( 1.f - a.sample( {} ).surfaceCm ) / 3.f;
	for ( const auto& q : f.active() ) {
		require( q.material == Material::Spray && q.cargo.id && q.cargo.kg > 0 && !q.precipitation &&
					 q.massKg() == float( q.cargo.kg ) && std::abs( q.start - contact ) < 2.e-6f,
				 "incomplete cargo" );
		kilograms += q.cargo.kg;
	}
	require( std::abs( a.balance().airborneKg - kilograms ) < 1.e-15, "missing airborne load" );
	auto reverse = f;
	auto b = a;
	RigidIndex scene;
	scene.build( {} );
	weather::Exposure dry;
	int n = 0;
	for ( ; n < 230 && !f.active().empty(); ++n ) {
		f.step( scene, a, dry, earth );
		reverse.stepBatch( scene, b, dry, earth, nullptr, nullptr, []( size_t count, auto action ) {
			while ( count )
				action( --count );
		} );
		a.step( earth );
		b.step( earth );
		require( f.digest() == reverse.digest() && a.digest() == b.digest(), "job order changed water" );
		double outstanding = 0;
		for ( const auto& q : f.active() )
			outstanding += q.cargo.kg;
		require( std::abs( a.balance().airborneKg - outstanding ) < 1.e-14, "stale airborne load" );
	}
	require( f.active().empty() && f.immersed() == launches && a.balance().exportedKg == 0,
			 "unreturned spray" );
	require( !a.settle( first, {}, {} ), "replayed cargo" );
	require( a.balance().rainM3 == 0 && std::abs( a.balance().sprayM3 ) < 1.e-14,
			 "spray counted as atmosphere" );
	std::printf( "Spray %u trajectories, %.9f g, %u liquid returns in %d intervals, exact reversed commit\n",
				 launches, kilograms * 1000, f.immersed(), n );
}

// Spray from warmed water lands back in it at the density it left with. The launch and the landing are both
// paid through the inventory here, where exchange() has none.
void warmReturn() {
	Warmed w;
	Particles f;
	const auto before = w.water.balance();
	const unsigned launches = w.strike( f );
	require( launches && launches == f.active().size(), "no spray left the warmed channel" );
	const auto flying = w.water.balance();
	require( flying.airborneKg > 0 && flying.sprayM3 > 0 && w.keeper.stock.sums().out.massKg > 0,
			 "the launch was not paid for" );
	RigidIndex scene;
	scene.build( {} );
	for ( int n = 0; n < 230 && !f.active().empty(); ++n )
		f.step( scene, w.water, {}, earth, nullptr, nullptr, {}, nullptr, w.keeper );
	const auto after = w.water.balance();
	require( f.active().empty() && f.immersed() == launches && after.airborneKg == 0 && after.heldKg == 0 &&
				 after.exportedKg == 0,
			 "spray did not come back to the water it left" );
	// The channel has its volume back, the inventory its mass and heat, and the two agree in every cell.
	require( after.sprayM3 == 0 && std::abs( after.liquidM3 - before.liquidM3 ) < 1.e-11,
			 "the return was booked at another density than the launch" );
	const auto held = w.keeper.stock.check( w.water );
	require( std::abs( w.keeper.stock.airborne().landedKg - flying.airborneKg ) < 1.e-15 &&
				 held.maxMismatch < 1.e-11 && std::abs( held.massError ) < 1.e-8 &&
				 std::abs( held.energyError ) < 1.e-2,
			 "the inventory lost part of a drop" );
	for ( int d = 0; d < 2; ++d )
		require( std::abs( after.offeredNs[d] - flying.offeredNs[d] - w.keeper.landedNs[d] ) < 1.e-15 &&
					 std::abs( after.deliveredNs[d] + after.wallNs[d] - after.offeredNs[d] ) < 1.e-15,
				 "a landing lost part of its momentum" );
	std::printf( "Warmed channel: %u drops, %.9f g landed, volume %.3g m3, mass %.3g kg, heat %.3g J off\n",
				 launches, w.keeper.stock.airborne().landedKg * 1000, after.liquidM3 - before.liquidM3,
				 held.massError, held.energyError );
}

// A landing measured in one liquid is not paid into another that has taken its place. Level, current and extent
// are the same here, so the density is all that tells the two apart.
void replaced() {
	Warmed w;
	const V3 aside{ 1000, 0, 0 };
	std::array<FluidBox, 2> poured{
		w.basin, liquids::fill( 2, low + aside, high + aside, resources::LiquidMaterial::FreshWater, 293.15 ) };
	const auto pour = [&] {
		require( w.water.setWater( poured ), "a channel would not take its liquid" );
		w.keeper.stock.connect( w.water, 1. );
	};
	pour();
	Particles f;
	require( w.strike( f ), "no drop to carry across" );
	const auto drop = f.active().front();
	const V3 fall{ .3f, 0, -1 };
	const auto across = [&]( const FluidWorld& water ) {
		return water.entry( aside + V3{ 0, 0, 5 }, aside - V3{ 0, 0, 5 }, drop.radiusCm );
	};
	const auto measured = across( w.water );
	require( measured.reach == 2, "the drop missed the second channel" );
	auto kept = w;
	require( kept.water.settle( drop.cargo, measured, fall, kept.keeper ) && !kept.water.balance().heldKg,
			 "the landing was refused where nothing had changed" );

	poured[1] = liquids::fill( 2, low + aside, high + aside, resources::LiquidMaterial::Glycerol, 293.15 );
	pour();
	const auto now = across( w.water );
	const auto stood = w.water.digest();
	require( now.reach == 2 && now.fraction == measured.fraction &&
				 simd_all( now.pointCm == measured.pointCm ) &&
				 simd_all( now.currentMps == measured.currentMps ) && now.densityKgM3 != measured.densityKgM3,
			 "more than the liquid changed" );
	require( !w.water.settle( drop.cargo, measured, fall, w.keeper ) && w.water.digest() == stood,
			 "a landing measured in water was paid into glycerol" );
	// Measured again in what is there now, it has landed, and the inventory keeps it out.
	const auto before = w.water.balance();
	require( w.water.settle( drop.cargo, now, fall, w.keeper ), "a true landing was lost" );
	const auto after = w.water.balance();
	require( after.heldKg == drop.cargo.kg && after.liquidM3 == before.liquidM3 &&
				 after.sprayM3 == before.sprayM3,
			 "water was mixed into glycerol" );
}

void exposure() {
	Particles p;
	weather::Exposure weather;
	weather.rain = 1;
	for ( int i = 0; i < 15; ++i )
		p.weather( weather, { 0, 0, 0 }, 18 );
	const unsigned weatherCount = unsigned( p.active().size() );
	require( weatherCount, "rain fixture" );
	p.emit( { 19, Material::Spray, {}, { 0, 0, 1 }, {}, 10, 1, .5f } );
	const auto n = p.active().size();
	require( n > weatherCount, "missing liquid" );
	std::vector<ParticleInstance> items( n );
	Submission cache;
	auto submitted = cache.write( items, {}, true, {}, {}, p.active(), {}, {}, true );
	require( submitted.transparent == n - weatherCount && !submitted.opaque, "rain and tracer overlap" );
	for ( size_t i = 0; i < n - weatherCount; ++i )
		require( items[i].exposure.z == 1.f, "non-atmospheric drops multiplied" );
	submitted = cache.write( items, {}, false, {}, {}, p.active() );
	require( submitted.transparent == n, "missing standalone rain" );
	unsigned matched = 0;
	for ( const auto& it : items )
		matched += it.prior.w > 0;
	require( matched == n - weatherCount, "submitted history leaked into a hidden draw" );
}
} // namespace
int main() {
	const FluidBox basin{ 1, low, high };
	FluidWorld still;
	require( still.setWater( { &basin, 1 } ), "fixture" );
	exchange( still );
	// Without an inventory a launch and a landing are both priced at the fill, whatever the cell has become.
	exchange( Warmed{}.water );
	warmReturn();
	replaced();
	exposure();
	return 0;
}
