#include "Game/Combat/Garment.hpp"
#include <cstdio>
#include <stdexcept>
namespace {
using namespace orra;
namespace ex = orra::physics::exchange;
using fabric::Binding;
using fabric::State;
using fabric::Wear;

void require( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
constexpr Binding hero{ 17, 3 };
struct Garment {
	DressStudy study;
	weave::Loom loom;
	Garment( weave::Material cloth = weave::Broadcloth, weave::Axis axis = weave::Axis::Stitch ) {
		auto& p = study.panel;
		study.cut[0] = { DressStudy::Fan, cloth, 3, 2, 0, 0, 1, 1, 0, 0, 7 };
		for ( unsigned k = 0; k < 6; ++k ) {
			weave::Guide g{};
			g.fabric = cloth;
			g.freeM = .025f;
			g.normal = V3{ 0, 0, 1 };
			g.areaM2 = .0025f;
			g.follow = 18;
			g.restCm = V3{ float( 5 * ( k % 3 ) ), float( 5 * ( k / 3 ) ), 0 };
			p.guide.push_back( g );
		}
		p.link( 0, axis == weave::Axis::Warp ? 3 : 1, axis );
		p.link( 4, 5, weave::Axis::Stitch );
		p.finish();
		loom.prepare( p );
		loom.initialized = true;
		for ( unsigned k = 0; k < 6; ++k )
			loom.mark[k].point = p.guide[k].restCm * .01f;
		for ( size_t i = 0; i < p.edge.size(); ++i ) {
			const auto& e = p.edge[i];
			loom.pull[i] = { -1.e-5f, e.restM + e.slack };
			loom.mark[e.b].point *= 1.35f;
		}
		study.pins = { { 17, 1u << 16, 4u << 16 | 3, 0 },
					   { 20, 1u << 16, 4u << 16 | 3, 1u << 16 },
					   { 30, 1u << 16, 4u << 16 | 3, 2u << 16 } };
	}
	ex::Observation touch( double work, uint64_t tick = 1, uint32_t pair = 61 ) const {
		const auto p = fabric::atGuide( study, 0 );
		ex::Observation q{};
		q.a.owner = hero.owner;
		q.a.generation = hero.generation;
		q.a.feature = 771;
		q.a.chart = ex::Chart{ p.cut, 0, p.grid, {} };
		q.a.material = p.material;
		q.a.areaCm2 = 1.;
		q.a.localCm = V3{ 0, 0, 0 };
		q.a.allocated = ex::Settlement{ work, work };
		q.b.owner = 24;
		q.b.generation = 1;
		q.b.feature = 85;
		q.tick = tick;
		q.pair = pair;
		q.ordinal = 1;
		q.fraction = .5;
		q.normal = V3{ 0, 0, 1 };
		const V3 j = study.panel.edge[0].axis == weave::Axis::Warp ? V3{ 0, -1, 0 } : V3{ -1, 0, 0 };
		q.impulse = ex::Impulse{ 1., j };
		q.relativeBeforeMps = -j * float( work * 2. ) - q.normal;
		q.relativeAfterMps = q.normal;
		q.phase = ex::Phase::First;
		return q;
	}
	bool send( Wear& w, const ex::Observation& q, uint64_t producer = 45 ) const {
		auto view = w.observe( study, loom );
		return ex::publish(
			{ std::span( &q, 1 ), q.a.allocated ? q.a.allocated : q.b.allocated, ex::Source::Cloth, producer },
			view );
	}
};

void separation() {
	const Garment g;
	Wear condition( hero );
	const auto q = g.touch( .30 );
	require( g.send( condition, q ), "solver rejected fixture" );
	const auto point = condition.edge( 0 );
	require( point.state() == State::SeamOpen && point.grid.x == 0 && point.grid.y == 0 && point.cut == 1 &&
				 point.dissipatedJ == double( fabric::profile( weave::Broadcloth ).data.sewnJcm2 ) &&
				 condition.allocatedJ() == .30 && condition.spentJ() == point.dissipatedJ &&
				 condition.remainderJ() > 0,
			 "Paid tension did not open its own seam" );
	require( condition.edge( 1 ).state() == State::Sound, "Seam failure propagated without evidence" );
	require( g.study.panel.edge[0].axis == weave::Axis::Stitch && g.study.panel.edge[0].k > 0,
			 "Mutated rest mesh" );
	require( g.send( condition, q ) && condition.edge( 0 ).dissipatedJ == point.dissipatedJ, "Replayed work" );
}
void contacts() {
	const Garment g;
	for ( int pass = 0; pass < 14; ++pass ) {
		Wear state( hero );
		auto q = g.touch( .8 );
		auto source = g;
		switch ( pass ) {
			case 0:
				q.phase = ex::Phase::Leaving;
				break;
			case 1:
				q.phase = ex::Phase::Unknown;
				break;
			case 2:
				q.a.allocated.reset();
				q.impulse.reset();
				break;
			case 3:
				q.a.areaCm2.reset();
				break;
			case 4:
				q.a.generation++;
				break;
			case 5:
				q.a.owner++;
				break;
			case 6:
				q.a.material = fabric::profile( weave::Taffeta ).uuid;
				break;
			case 7:
				q.a.chart->grid.x = .5f;
				break;
			case 8:
				q.a.chart->cut = 2;
				break;
			case 9:
				q.a.chart.reset();
				break;
			case 10:
				q.a.chart->site = 194;
				break;
			case 11:
				source.loom.pull[0].lambda = 0;
				break;
			case 12:
				source.loom.mark[1].point.x = .04f;
				break;
			case 13:
				q.impulse->tangentNs = -q.impulse->tangentNs;
				q.relativeBeforeMps = V3{ -1, 0, -1 };
				break;
		}
		require( source.send( state, q ) && state.edge( 0 ).state() == State::Sound, "Unsupported tear" );
	}
	Wear mirrored( hero );
	auto q = g.touch( .34 );
	std::swap( q.a, q.b );
	q.normal = -q.normal;
	q.impulse->tangentNs = -q.impulse->tangentNs;
	q.relativeBeforeMps = -*q.relativeBeforeMps;
	q.relativeAfterMps = -*q.relativeAfterMps;
	require( g.send( mirrored, q ) && mirrored.edge( 0 ).state() == State::SeamOpen,
			 "Surface ordering changed condition" );
}
void follows() {
	for ( const auto wet : { 0.f, 1.f } ) {
		Garment g;
		auto& panel = g.study.panel;
		const auto edge = panel.edge[0];
		std::array<weave::Support, 6> frame;
		for ( unsigned i = 0; i < 6; ++i )
			frame[i] = { panel.guide[i].restCm, panel.guide[i].normal };
		constexpr float dt = 1.f / 120;
		g.loom.solve( panel, frame, {}, {}, dt, true );
		frame[1].cm.x += 1.4f;
		frame[5].cm.x += 1.4f;
		const V4 moisture = V4{} + wet;
		g.loom.solve( panel, frame, {}, {}, dt, false, moisture );
		require( g.loom.pull[0].lambda < 0 && g.loom.pull[1].lambda < 0,
				 "Tension trial did not engage both joins" );
		Wear loose( hero ), intact( hero );
		const auto receipt = g.touch( .55 );
		require( g.send( loose, receipt ) && loose.edge( 0 ).open(),
				 "Measured taut stitch remained intact after paid rupture" );
		auto whole = g.loom, released = g.loom;
		auto distance = []( const auto& x ) { return simd_distance( x.mark[0].point, x.mark[1].point ); };
		require( distance( whole ) == distance( released ), "Condition teleported a guide before solve" );
		int tensionSamples = 0, slackSamples = 0, lead = -1;
		for ( int tick = 0; tick < 60; ++tick ) {
			whole.solve( panel, frame, {}, {}, dt, false, moisture, intact.bonds() );
			released.solve( panel, frame, {}, {}, dt, false, moisture, loose.bonds() );
			const float a = whole.pull[0].lambda, b = released.pull[0].lambda;
			std::printf(
				"Trial %.0f %d intact %.10g release %.10g span mm %.8g %.8g target %.8g %.8g pullN %.8g %.8g\n",
				wet, tick, a, b, distance( whole ) * 1.e3, distance( released ) * 1.e3, whole.pull[0].target,
				released.pull[0].target, whole.mark[0].tensionN, released.mark[0].tensionN );
			require( b == 0 && released.mark[0].tensionN == 0 && released.mark[1].tensionN == 0 && a <= 0,
					 "Open sewing still pulled the panel" );
			if ( a < 0 )
				++tensionSamples;
			else
				++slackSamples;
			if ( lead < 0 && distance( released ) > distance( whole ) )
				lead = tick;
			require( simd_all( whole.mark[4].point == released.mark[4].point ) &&
						 simd_all( whole.mark[5].point == released.mark[5].point ) &&
						 whole.pull[1].lambda == released.pull[1].lambda,
					 "Unrelated sewing changed" );
			if ( !tick && a < 0 )
				require( distance( released ) > distance( whole ), "No release on first loaded step" );
		}
		std::printf( "Steps taut %d slack %d opened lead %d\n", tensionSamples, slackSamples, lead );
		require( tensionSamples > 0 && lead >= 0, "No control tension or physical separation" );
		require( distance( released ) > distance( whole ) && panel.edge[0].k == edge.k &&
					 panel.edge[0].slack == edge.slack,
				 "Release did not survive or changed authored rest" );
		std::printf( "Cloth wet %.0f intact vs opened gap %.3f %.3f mm\n", wet, distance( whole ) * 1000.,
					 distance( released ) * 1000. );
	}
}
void continuation() {
	Garment g( weave::Broadcloth, weave::Axis::Fill );
	Wear active( hero );
	auto dose = g.touch( .15, 10 );
	require( g.send( active, dose ), "Missing build-up" );
	const auto saved = active.save();
	require( saved.changes.size() == 1 && saved.layout && saved.seen.size() == 1, "Missing history" );
	auto clone = g;
	const Binding reloaded{ hero.owner, hero.generation + 5 };
	auto copy = Wear::restore( reloaded, clone.study, saved );
	auto late = g.touch( .14, 11 );
	require( clone.send( copy, late ) && copy.edge( 0 ).exposure == active.edge( 0 ).exposure,
			 "Previous live generation charged the reloaded garment" );
	dose.a.generation = reloaded.generation;
	require( clone.send( copy, dose ) && copy.edge( 0 ).exposure == active.edge( 0 ).exposure,
			 "Duplicate same-tick exposure after reload" );
	require( g.send( active, late ), "Missing later payment" );
	late.a.generation = reloaded.generation;
	require( clone.send( copy, late ) && copy.edge( 0 ).open() &&
				 copy.edge( 0 ).state() == active.edge( 0 ).state() && copy.spentJ() == active.spentJ() &&
				 copy.bonds()[0].open() && !copy.bonds()[1].open(),
			 "Partial load was not preserved" );
	auto again = Wear::restore( reloaded, clone.study, copy.save() );
	again.release();
	require( again.edge( 0 ).open() && again.edge( 1 ).state() == State::Sound, "Reload healed a split" );
	for ( int k = 0; k < 12; ++k ) {
		auto bad = saved;
		auto fixture = g;
		auto& p = fixture.study.panel;
		if ( k == 0 )
			++bad.owner;
		if ( k == 1 )
			std::swap( p.edge[0], p.edge[1] );
		if ( k == 2 )
			++fixture.study.pins[1].site;
		if ( k == 3 )
			p.guide[0].fabric = weave::Taffeta;
		if ( k == 4 )
			p.edge[0].restM += 1.e-4f;
		if ( k == 5 )
			bad.changes.push_back( bad.changes[0] );
		if ( k == 6 )
			bad.changes[0].mark.exposure = NAN;
		if ( k == 7 )
			bad.allocatedJ = 0;
		if ( k == 8 )
			bad.seen.push_back( bad.seen[0] );
		if ( k == 9 )
			bad.changes[0].mark.stitch = true;
		if ( k == 10 )
			bad.changes[0].mark.grid.x = -3;
		if ( k == 11 )
			bad.changes[0].edge = 9;
		bool rejected = false;
		try {
			(void)Wear::restore( reloaded, fixture.study, bad );
		} catch ( const std::invalid_argument& ) {
			rejected = true;
		}
		require( rejected, "Mismatched garment history accepted" );
	}
	const fabric::Layout index( g.study );
	for ( unsigned k = 0; k < g.study.panel.guide.size(); ++k ) {
		std::vector<uint32_t> direct;
		for ( unsigned i = 0; i < g.study.panel.edge.size(); ++i ) {
			auto& edge = g.study.panel.edge[i];
			if ( fabric::Layout::loadBearing( edge.axis ) && ( edge.a == k || edge.b == k ) )
				direct.push_back( i );
		}
		require( std::ranges::equal( index.around( k ), direct ), "Indexed links disagree with rest mesh" );
	}
	std::puts( "Continued material exposure and 12 incompatible saves checked" );
}
void loadedFabric() {
	const Garment warp( weave::Broadcloth, weave::Axis::Warp ), fill( weave::Broadcloth, weave::Axis::Fill );
	Wear a( hero ), b( hero ), c( hero );
	require( warp.send( a, warp.touch( .27 ) ) && fill.send( b, fill.touch( .27 ) ), "Directional fixtures" );
	require( a.edge( 0 ).state() == State::Frayed && b.edge( 0 ).state() == State::Torn,
			 "Lost weave direction" );
	for ( uint32_t i = 0; i < 27; ++i ) {
		auto q = fill.touch( .01, 1 + i );
		if ( i )
			q.phase = ex::Phase::Persisting;
		require( fill.send( c, q ), "Unpaid interval" );
	}
	require( c.edge( 0 ).state() == b.edge( 0 ).state() &&
				 std::abs( c.edge( 0 ).dissipatedJ - b.edge( 0 ).dissipatedJ ) < 1.e-12,
			 "Wear changed with sampling frequency" );
	require( std::abs( c.remainderJ() - b.remainderJ() ) < 1.e-12 &&
				 std::abs( c.allocatedJ() - .27 ) < 1.e-12 && c.remainderJ() > 0 &&
				 std::abs( c.spentJ() - c.edge( 0 ).dissipatedJ ) < 1.e-12,
			 "Unassigned work vanished after early rupture" );
	const auto paid = c.allocatedJ();
	auto again = fill.touch( .063, 26 );
	fill.send( c, again );
	require( c.allocatedJ() == paid && std::abs( c.edge( 0 ).dissipatedJ - b.edge( 0 ).dissipatedJ ) < 1.e-12,
			 "Stale publication" );
	const auto broken = c.edge( 0 );
	c.release();
	require( c.edge( 0 ).state() == State::Torn && broken.cut == c.edge( 0 ).cut, "Release healed a tear" );
	Wear another( { hero.owner, hero.generation + 1 } );
	fill.send( another, again );
	require( another.edge( 0 ).state() == State::Sound, "Retired binding contaminated a new garment" );
}
} // namespace
void registration() {
	Registry w;
	constexpr uint32_t actor = 31;
	const auto bind = [&]( uint64_t article ) {
		auto e = w.create();
		require( w.bind( actor, e ), "No receiving actor" );
		impact::attachContact( w, e, actor );
		require( !fabric::address( w, actor ), "Garment invented from a body" );
		require( w.attach<fabric::Worn>( e, { actor, article } ), "Missing fitted article" );
		return e;
	};
	auto e = bind( hero.owner );
	const auto a = fabric::address( w, actor );
	require( a && a.wearer.entity == e && a.article.owner == hero.owner, "Missing article identity" );
	Garment g;
	fabric::Garment state;
	state.equip( w, a, g.study );
	const auto pay = [&]( fabric::Address dest, uint32_t pair, double work ) {
		auto q = g.touch( work, 21, pair );
		q.a.generation = dest.article.generation;
		q.a.owner = dest.article.owner;
		return state.apply( w, dest, g.study, g.loom,
							{ std::span( &q, 1 ), q.a.allocated, ex::Source::Cloth, 45 } );
	};
	const auto digest = [&]() {
		std::vector<double> values;
		state.visit( [&]( double x ) { values.push_back( x ); } );
		return values;
	};
	require( pay( a, 13, .12 ) && pay( a, 8, .03 ) && !pay( a, 8, .03 ),
			 "Double application or pair order sensitivity" );
	const auto view = digest();
	const auto copy = w;
	require( fabric::current( copy, a ) == a, "Registry copy invalidated a read-only probe" );
	require( w.replace<fabric::Worn>( e, { actor, hero.owner } ) && !pay( a, 14, .2 ),
			 "Replaced garment leaked work" );
	const auto b = fabric::address( w, actor );
	require( b.article.generation != a.article.generation && !pay( b, 14, .2 ),
			 "Adopted a fresh binding implicitly" );
	state.equip( w, b, g.study );
	require( !pay( b, 8, .03 ) && view == digest(),
			 "A rebind duplicated a contact or changed the replay digest" );
	auto preserved = state.state()->save();
	require( w.replace<impact::ContactBody>( e, { actor } ) && !pay( b, 14, .2 ),
			 "Transfer crossed a withdrawn body" );
	const auto c = fabric::address( w, actor );
	state.equip( w, c, g.study );
	require( pay( c, 14, .2 ) && state.bonds()[0].open(), "No rupture after binding renewal" );
	state.release();
	require( state.bonds()[0].open() && !state.bonds()[1].open(), "Physical reset mended the garment" );
	require( w.destroy( e ), "Withdrawal failed" );
	const auto next = bind( hero.owner + 1 );
	require( next.index == e.index && next.generation != e.generation && !pay( c, 19, 1. ),
			 "Entity reuse accepted a stale contact" );
	const auto d = fabric::address( w, actor );
	bool refused = false;
	try {
		state.equip( w, d, g.study, &preserved );
	} catch ( const std::invalid_argument& ) {
		refused = true;
	}
	require( refused && state.wearing( c ), "A mismatched archive replaced a garment" );
	state.equip( w, d, g.study );
	require( !state.wearing( c ) && state.bonds().empty(), "Fresh article inherited stale marks" );
	state.unequip();
	require( !state.active() && !pay( d, 22, .2 ) && digest().empty(),
			 "Detached garment still consuming contacts" );
}
int main() {
	try {
		registration();
		separation();
		contacts();
		continuation();
		loadedFabric();
		follows();
		std::puts( "FabricConditionTest passed" );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "FabricConditionTest failed %s\n", e.what() );
		return 1;
	}
}
