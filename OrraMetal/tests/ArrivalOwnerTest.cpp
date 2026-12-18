#include "Game/Combat/ArrivalOwner.hpp"
#include "Game/Physics/DriveFrame.hpp"
#include <limits>
#include <stdexcept>

using namespace orra;
using namespace orra::physics;
using impact::currentSite;
namespace {
void require( bool value, const char* why ) {
	if ( !value )
		throw std::logic_error( why );
}
struct SceneOwners {
	Registry world;
	DriveBindings bindings;
	Entity add( uint32_t instance, const ContactPattern& pattern ) {
		const auto owner = world.create();
		require( world.bind( instance, owner ), "Missing test owner" );
		bindings.attach( world, owner, instance, pattern );
		return owner;
	}
	Arrival row( Entity owner, uint16_t station, uint8_t part ) const {
		const auto address = world.get<Driven>( owner )->shape.state;
		Arrival a{};
		a.site = address.root | station;
		a.instance = address.instance;
		a.part = part;
		return a;
	}
};

void worn() {
	SceneOwners s;
	const Entity e = s.add( impact::nell, patterns::Receiver );
	auto check = [&]( uint16_t code, uint8_t part, bool valid ) {
		const auto a = s.row( e, code, part );
		static_assert( noexcept( currentSite( s.world, e, a ) ) );
		require( currentSite( s.world, e, a ) == valid, "Wrong wearable station" );
	};
	check( 1, anatomy::Pelvis, true );
	check( 0, anatomy::Pelvis, false );
	check( ( anatomy::Head << 8 ) | 2, anatomy::Head, true );
	check( ( anatomy::Head << 8 ) | 2, anatomy::Neck, false );
	check( applause::Receipt::capacity + 1, anatomy::Pelvis, false );
	check( ( anatomy::Count << 8 ) | 1, anatomy::Count, false );
	check( 0x2000, anatomy::CuffL, true );
	check( 0x2001, anatomy::CuffR, true );
	check( 0x2000, anatomy::CuffR, false );
	check( 0x2002, anatomy::CuffR, false );
	for ( unsigned side : { 0u, 1u } )
		for ( unsigned k = 0; k < 16; ++k )
			check( uint16_t( 0x3000u | ( side << 4 ) | k ), side ? anatomy::FootR : anatomy::FootL,
				   k == 0 || k == 1 || k == 2 || k == 9 );
	check( 0x3020, anatomy::FootL, false );
	check( 0x3010, anatomy::FootL, false );
	check( 0x8004, UINT8_MAX, false );
	auto tread = s.row( e, 0x3000, anatomy::FootL );
	tread.cause = Arrival::Cause::Landing;
	require( !currentSite( s.world, e, tread ), "Landing borrowed a tread contact" );
	tread.cause = Arrival::Cause( 255 );
	require( !currentSite( s.world, e, tread ), "Unknown producer borrowed a tread contact" );

	const auto cuff = s.row( e, 0x2000, anatomy::CuffL );
	DrivenSites<2> pose;
	require( !currentSite( s.world, e, cuff, pose.span() ), "Absent mount accepted" );
	Probe probe{};
	probe.id = cuff.site;
	probe.instance = cuff.instance;
	probe.part = cuff.part;
	pose.add( probe );
	require( currentSite( s.world, e, cuff, pose.span() ), "Present mount lost" );
	++pose.points[0].part;
	require( !currentSite( s.world, e, cuff, pose.span() ), "Conflicting sampled part accepted" );
	pose.points[0] = probe;
	pose.points[0].instance = 42;
	require( !currentSite( s.world, e, cuff, pose.span() ), "Conflicting sampled owner accepted" );
	pose.points[0] = probe;
	pose.add( probe );
	require( !currentSite( s.world, e, cuff, pose.span() ), "Ambiguous sampled address accepted" );
}

void landing() {
	SceneOwners s;
	const auto player = s.add( impact::nell, patterns::Receiver );
	const auto other = s.add( 80, patterns::PairedPalm );
	DrivenSites<1> pose;
	auto a = s.row( player, UINT16_MAX, UINT8_MAX );
	a.cause = Arrival::Cause::Landing;
	a.appliedToRecipient = true;
	a.worldCm = { -1.f, 100.f, 10.f };
	constexpr uint64_t tile = 0x1fffull << 48;
	a.source = tile | ( StaticTile{ -1, 1 }.index() + 1u );
	auto valid = [&]( const Arrival& row ) { return currentSite( s.world, player, row, pose.span() ); };
	require( currentSite( s.world, player, a ) && valid( a ), "Landing required a fictitious probe" );
	auto bad = a;
	bad.worldCm.x = 0.f;
	require( !valid( bad ), "Adjacent static tile accepted" );
	for ( float x : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
					  float( StaticTile::halfWidth * StaticTile::centimetres ) } ) {
		bad.worldCm.x = x;
		require( !valid( bad ), "Invalid fallback coordinate accepted" );
	}
	bad.source = tile;
	require( valid( bad ), "Outside support lost its reserved origin" );
	bad.worldCm.x = 0.f;
	require( !valid( bad ), "Outside sentinel accepted in the map" );
	bad.worldCm.x = std::numeric_limits<float>::infinity();
	require( !valid( bad ), "Sentinel accepted an infinite location" );
	bad = a;
	bad.source |= uint64_t{ 1 } << 32;
	require( !valid( bad ), "Malformed tile ID accepted" );
	bad = a;
	bad.source = 0;
	require( !valid( bad ), "Missing static contact source" );
	bad.source = a.site;
	require( !valid( bad ), "Driven owner stood in for static source" );
	a.source = ( uint64_t{ 1 } << 60 ) | ( uint64_t{ 21 } << 32 ) | 3u;
	require( valid( a ), "Authored static collider rejected" );
	bad = a;
	bad.appliedToRecipient = false;
	require( !valid( bad ), "Landing could apply the physical response twice" );
	bad = a;
	bad.chart = true;
	require( !valid( bad ), "Landing claimed a material chart" );
	bad = a;
	bad.part = anatomy::FootR;
	require( !valid( bad ), "Landing claimed a foot" );
	bad = a;
	bad.cause = Arrival::Cause::Dynamic;
	require( !currentSite( s.world, player, bad ), "Dynamic event borrowed the landing station" );
	bad = a;
	bad.instance = 80;
	bad.site = s.row( other, UINT16_MAX, UINT8_MAX ).site;
	require( !currentSite( s.world, other, bad, pose.span() ), "Wrong profile claimed a player landing" );
	const auto tread = s.row( player, 0x3010, anatomy::FootR );
	require( !valid( tread ), "Dynamic event lost its pose requirement" );
	Probe p{};
	p.id = tread.site;
	p.instance = tread.instance;
	p.part = tread.part;
	pose.add( p );
	require( valid( a ) && valid( tread ), "Tread and landing addresses interfered" );
	bad = a;
	bad.site = tread.site;
	require( !valid( bad ), "Real tread probe used as a landing address" );
	require( s.world.destroy( player ), "Player placement not retired" );
	const auto now = s.add( impact::nell, patterns::Receiver );
	require( !valid( a ) && !currentSite( s.world, now, a, pose.span() ),
			 "Landing crossed placement lifetime" );
	a.site = s.row( now, UINT16_MAX, UINT8_MAX ).site;
	require( currentSite( s.world, now, a, pose.span() ), "Current root incorrectly required a tread" );
}

void articulated() {
	SceneOwners s;
	Actor a{};
	a.instance = 376;
	a.action = patterns::PairedPalm.data.motionKey;
	const auto owner = s.add( a.instance, patterns::PairedPalm );
	const auto all = observePose( s.world, a.instance, ArticulatedFrame{ a, {} } );
	require( all && all.value().count == 78, "Incomplete test pose" );
	a.aim.detached = 1u << 2;
	a.aim.disabled = 1u << 9;
	const auto remaining = observePose( s.world, a.instance, ArticulatedFrame{ a, {} } );
	require( remaining && remaining.value().count == 71, "Unexpected absent part count" );
	for ( const Probe& point : all.value().span() ) {
		Arrival hit{};
		hit.site = point.id;
		hit.instance = point.instance;
		hit.part = point.part;
		require( currentSite( s.world, owner, hit, all.value().span() ), "Rejected generated pose" );
		require( currentSite( s.world, owner, hit, remaining.value().span() ) == ( point.part != 2 ),
				 "Part disappeared or migrated on compaction" );
		hit.part ^= 1u;
		require( !currentSite( s.world, owner, hit ), "Wrong part accepted" );
	}
	for ( uint16_t k : { 0, 40, 256, 296, 513, 0x8004 } )
		require( !currentSite( s.world, owner, s.row( owner, k, 0 ) ), "Out-of-range moving station" );
}

void aliases() {
	// Waterplane stations 1 through 6 overlap the palm codes. Changing
	// the part on an unsupported arrival must never grant it authority.
	for ( const auto* pattern : { &patterns::Waterplane, &patterns::Transport } ) {
		SceneOwners s;
		const Entity old = s.add( 98, *pattern );
		const auto prior = s.row( old, 1, 0 );
		require( !currentSite( s.world, old, prior ) && !currentSite( s.world, old, s.row( old, 0x8004, 0 ) ),
				 "Unsupported driver used a mapped part" );
		require( s.world.destroy( old ), "Missing old driver" );
		const Entity renewed = s.add( 98, patterns::PairedPalm );
		const auto valid = s.row( renewed, 1, 0 );
		require( prior.site != valid.site && currentSite( s.world, renewed, valid ) &&
					 !currentSite( s.world, renewed, prior ),
				 "Previous placement root authorized a new driver" );
	}
	SceneOwners s;
	const auto other = s.add( 32, patterns::Receiver ), player = s.add( impact::nell, patterns::PairedPalm );
	require( !currentSite( s.world, other, s.row( other, 1, 0 ) ) &&
				 !currentSite( s.world, player, s.row( player, 1, 0 ) ),
			 "Misassigned role inherited a material chart" );
}
void lifetime() {
	SceneOwners s;
	const auto old = s.add( 51, patterns::PairedPalm );
	const auto other = s.add( 52, patterns::PairedPalm );
	const auto hit = s.row( old, 1, 0 );
	require( currentSite( s.world, old, hit ) && !currentSite( s.world, other, hit ) &&
				 !currentSite( s.world, {}, hit ),
			 "Wrong entity accepted" );
	require( s.world.destroy( old ), "Failed to retire placement" );
	const auto now = s.add( 51, patterns::PairedPalm );
	const auto fresh = s.row( now, 1, 0 );
	require( old.index == now.index && old != now && currentSite( s.world, now, fresh ) &&
				 !currentSite( s.world, now, hit ) && !currentSite( s.world, old, fresh ),
			 "Recycled address inherited contact" );
	const auto base = *s.world.get<Driven>( now );
	auto change = [&]( Driven broken, Arrival a ) {
		require( s.world.replace( now, broken ) && !currentSite( s.world, now, a ),
				 "Invalid placement accepted" );
	};
	auto broken = base;
	broken.shape.state.instance = 52;
	change( broken, fresh );
	for ( uint64_t root : { uint64_t( 3 ) << 60, ( uint64_t( 2 ) << 60 ) | ( uint64_t( 1 ) << 16 ),
							base.shape.state.root | 1u } ) {
		broken = base;
		broken.shape.state.root = root;
		auto candidate = fresh;
		candidate.site = root | 1u;
		change( broken, candidate );
	}
	const ContactPattern mismatch{ patterns::PairedPalm.uuid, patterns::Transport.data };
	const ContactPattern foreign{ patterns::Waterplane.uuid, patterns::PairedPalm.data };
	for ( const ContactPattern* pattern :
		  { &patterns::Transport, &patterns::Waterplane, &patterns::Receiver, &mismatch, &foreign } ) {
		broken = base;
		broken.shape.base = pattern;
		change( broken, fresh );
	}
	require( s.world.remove<Driven>( now ) && !currentSite( s.world, now, fresh ), "Removed driver accepted" );
}
} // namespace
int main() {
	worn();
	landing();
	articulated();
	aliases();
	lifetime();
}
