#include "Game/Physics/DriveFrame.hpp"
#include "Game/Runtime/Residency.hpp"
#include "Game/Runtime/Observe.hpp"
#include <cstdio>
#include <stdexcept>
#include <unordered_set>
using namespace orra;
using namespace orra::physics;
namespace {
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
void reorder() {
	Registry entities;
	DriveBindings bindings;
	auto attach = [&]( uint32_t id ) {
		auto e = entities.create();
		check( entities.bind( id, e ), "Bind support" );
		bindings.attach( entities, e, id, patterns::Transport );
		return e;
	};
	auto a = attach( 113 ), b = attach( 114 );
	const BoundFrame mobile{ 9, { 5, 9, 11 }, { 4, 4, 8 } };
	auto address = [&]( uint32_t id, BoundFrame x ) {
		const auto r = observePose( entities, id, x );
		check( r && r.value().count == 1, "Missing connected support" );
		const auto& bound = r.value().points[0];
		check( bound.halfSpineCm == 4.f && bound.radiusCm == 4.f && simd_all( bound.extentCm() == x.halfCm ),
			   "Wrong transport extent" );
		return r.value().points[0].id;
	};
	auto first = mobile;
	first.site = 8;
	const auto m = address( 113, mobile );
	check( m != address( 113, first ) && m != address( 114, mobile ), "Different sites share history" );
	check( entities.get<Driven>( a )->shape.base == entities.get<Driven>( b )->shape.base,
		   "Duplicated base data" );
	auto shifted = mobile;
	shifted.localCm.x += 2;
	check( address( 113, shifted ) == m, "Moved support changed history" );
	const auto before = a.send( ObservePose<BoundFrame>{ 113 } );
	const auto twice = before.zip( before ).run( Context<BoundFrame>{ entities, mobile } );
	check( twice && twice.value().first.points[0].id == twice.value().second.points[0].id,
		   "Read effect mutated contact" );
	check( !a.send( ObservePose<BoundFrame>{ 114 } ).run( Context<BoundFrame>{ entities, mobile } ),
		   "Wrong owner accepted" );
	check( entities.destroy( a ), "Remove support" );
	const auto c = attach( 113 );
	check( c.index == a.index && c.generation != a.generation && address( 113, mobile ) != m,
		   "Recycled pose inherited contacts" );
	const auto stale = before.run( Context<BoundFrame>{ entities, mobile } );
	check( !stale && std::get<Delivery>( stale.error() ) == Delivery::Stale, "Stale effect rebound" );
	shifted.site = 0;
	check( !observePose( entities, 113, shifted ), "Missing station accepted" );
	check( entities.remove<Driven>( b ) && !observePose( entities, 114, mobile ),
		   "Detached component still receives" );
}
void disappear() {
	Registry entities;
	Residency live;
	Entity wearer, camera;
	live.initialize( entities, wearer, camera );
	Rig rig;
	const auto body = receiver( rig );
	PoseContacts samples;
	Procession group;
	DriveBindings fixture;
	auto owner = entities.create();
	check( entities.bind( 391, owner ), "Support receiver" );
	fixture.attach( entities, owner, 391, patterns::Transport );
	Cast all, fewer;
	for ( unsigned i = 0; i < 19; ++i ) {
		const V3 p = { 28.f * i, -19, 16 };
		all.AddApparition( p, 8, 12, 391, uint16_t( i + 1 ) );
		if ( i % 3 != 0 )
			fewer.AddApparition( p + V3{ 1, 0, 0 }, 8, 12, 391, uint16_t( i + 1 ) );
	}
	samples.capture( entities, rig, body, all, group, {} );
	std::vector<Probe> original( samples.span().begin(), samples.span().end() );
	samples.capture( entities, rig, body, fewer, group, {} );
	check( samples.count + 7 == original.size(), "Missing support did not retire" );
	for ( const auto& probe : samples.span() ) {
		const auto old =
			std::find_if( original.begin(), original.end(), [&]( const auto& p ) { return p.id == probe.id; } );
		check( old != original.end(), "Surviving support lost history" );
		const float distance = simd_distance( old->localCm, probe.localCm );
		check( distance == ( ( probe.id >> 60 ) == 3 ? 1.f : 0.f ),
			   "List compaction became spurious velocity" );
	}
	auto remove = body;
	auto& chart = remove.gloves.body;
	const auto n = chart.start[applause::Receipt::Count];
	check( n > 50, "Unexpected receiving surface" );
	const auto duplicate = std::find( chart.parts.begin(), chart.parts.begin() + n, anatomy::Carried );
	if ( duplicate != chart.parts.begin() + n ) {
		const auto offset = duplicate - chart.parts.begin();
		for ( unsigned i = unsigned( offset ); i + 1 < n; ++i ) {
			chart.parts[i] = chart.parts[i + 1];
			chart.sites[i] = chart.sites[i + 1];
		}
		for ( auto& k : chart.start )
			if ( k > offset )
				--k;
		samples.capture( entities, rig, remove, fewer, group, {} );
		unsigned checked = 0;
		for ( const auto& p : samples.span() ) {
			if ( ( p.id >> 60 ) != 2 || ( ( p.id >> 8 ) & 255u ) == anatomy::Carried )
				continue;
			const auto prior =
				std::find_if( original.begin(), original.end(), [&]( const auto& q ) { return q.id == p.id; } );
			check( prior != original.end() && simd_all( prior->localCm == p.localCm ),
				   "Equipment changed anatomical history" );
			++checked;
		}
		check( checked > 50, "No anatomical controls" );
	}
}

void repertoire() {
	Registry entities;
	Residency live;
	Entity player, camera;
	live.initialize( entities, player, camera );
	Rig rig;
	Cast cast;
	Procession group;
	group.load();
	PoseContacts samples;
	unsigned peak = 0, ownerBound = 0, keel = 0, pair = 0;
	for ( int i = 0; i < 36; ++i ) {
		const auto start = Procession::reviewStart( i );
		group.review( i );
		group.step( 0, start );
		cast = Cast{};
		live.publish( entities, cast, group );
		group.RegisterContact( cast );
		for ( const auto& shape : cast.contactBounds() ) {
			check( shape.site && bool( entities.resolve( shape.instance ) ), "Anonymous movement contact" );
			++ownerBound;
		}
		rig.position = start;
		samples.capture( entities, rig, receiver( rig ), cast, group, districtOrigin( start ) );
		peak = std::max( peak, samples.count );
		std::unordered_set<uint64_t> unique;
		unsigned n = 0, soles = 0, observed = 0;
		for ( const auto& p : samples.span() ) {
			check( unique.insert( p.id ).second, "Contact alias" );
			n += ( p.id >> 60 ) == 3;
			check( p.observePassage == p.displaces, "Inactive or spurious passage binding" );
			if ( p.observePassage ) {
				const auto who = entities.resolve( p.instance );
				const auto* listener = entities.get<PassageObserver>( who );
				check( listener && listener->policy.state.root == ( p.id & ~0xffffull ) &&
						   listener->policy.state.instance == p.instance,
					   "Missing or crossed observer" );
				if ( p.instance == impact::nell )
					++soles;
				else
					++observed;
			}
		}
		check( soles == 8 && observed == ( i == 21	 ? 18u
										   : i == 30 ? 6u
													 : 0u ),
			   "Unregistered displacer or inert posture gaining a listener" );
		if ( i == 21 )
			pair = n;
		if ( i == 30 )
			keel = n;
	}
	std::printf( "36 forms, %u bound supports, peak %u, paired hull %u, keel %u\n", ownerBound, peak, pair,
				 keel );
	check( pair == 78 && keel == 6 && ownerBound >= 20, "Contact form lost coverage" );
}
} // namespace
int main() {
	reorder();
	disappear();
	repertoire();
	std::puts( "Typed pose sampling, station identity, clearance and stale controls passed" );
}
