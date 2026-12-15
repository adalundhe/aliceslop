#include "Procession.hpp"
#include "Physics/World.hpp"
#include "Combat/ArrivalPalm.hpp"
#include "RookContact.hpp"
#include "Weather.hpp"
#include "EncounterContact.hpp"
#include "City.hpp"
#include "GalleryRig.hpp"
#include "FerryRig.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <set>
namespace orra {
namespace {
enum Sign { Still, Cross, Approach, Withdraw, Near, Far, Move, East, West, Answer, Alternate, Centre };
struct Rite {
	Sign sign;
	float period, window;
	int beats;
	combat::Mobility base{}; // Fixed by default. Only a mobile chassis yields at the root.
};
constexpr Rite rites[] = { { Still, 3, .94f, 1 },
						   { Answer, 2.2f, .73f, 2 },
						   { Cross, pillar::period, pillar::window, 1 },
						   { Approach, vow::period, vow::window, 2 },
						   { Withdraw, 2.5f, .89f, 2 },
						   { Far, 2.9f, 1, 1 },
						   { Near, 2.8f, .74f, 1 },
						   { Alternate, 3, .9f, 2 },
						   { Withdraw, 2.8f, .93f, 1 },
						   { Move, 1.95f, .62f, 2 },
						   { Move, 2.45f, .94f, 3 },
						   { Centre, 2.7f, .72f, 1 },
						   { Withdraw, kiln::period, kiln::reply, 1, { 72.f, 132.f } },
						   { Cross, 2.6f, .95f, 2 },
						   { Still, 2.45f, .9f, 2 },
						   { Approach, 3.3f, .9f, 1 },
						   { Near, 2.4f, .97f, 2 },
						   { Answer, 1.8f, .75f, 2 },
						   { East, 3, .82f, 1 },
						   { Alternate, 2.8f, .96f, 2 },
						   { Far, 2.1f, .88f, 1 },
						   { Withdraw, 2.85f, .85f, 2 },
						   { Cross, court::period, court::window, 1, { 105.f, 96.f } },
						   { Cross, fall::period, fall::window, 1 },
						   { Still, 2, .86f, 2 },
						   { Move, 3.1f, 1, 1 },
						   { Near, 3.2f, .95f, 1 },
						   { Alternate, 2.65f, .93f, 2 },
						   { Far, 2.8f, .7f, 2 },
						   { Cross, 2.94f, .95f, 2 },
						   { West, quay::callSeconds, quay::replySeconds, 1 },
						   { Alternate, rook::period, rook::reply, 2 },
						   { Answer, 1.9f, .62f, 3 },
						   { Centre, 2.75f, .84f, 2 },
						   { Move, 1.95f, .73f, 3 },
						   { Approach, 2.4f, 1, 2 } };
static_assert( std::size( rites ) == Procession::types );
bool varied( int i ) {
	return rites[i].sign == Alternate || i == 3 || i == 21;
}
Sign action( int i, int round ) {
	auto s = rites[i].sign;
	return s == Alternate ? ( round % 2 ? West : East ) : s;
}
unsigned hash( unsigned i ) {
	i += 0x93f1b5ebu;
	i = ( i ^ ( i >> 16 ) ) * 0x7feb352du;
	i = ( i ^ ( i >> 15 ) ) * 0x846ca68bu;
	return i ^ ( i >> 16 );
}
// Restores and live selection must agree on which addresses can be won.
int CampaignType( int key ) {
	int cell = key % Procession::crossings;
	int x = cell % 400 - 200, y = cell / 400 - 150;
	if ( Cast::storyBlock( x, y ) )
		return -1;
	unsigned h = hash( cell );
	if ( key >= Procession::crossings ) {
		if ( h % 7 >= 2 )
			return -1;
		int type = 24 + int( ( h >> 5 ) % 12 );
		// A fixed vane and an open-water crossing both require open sky.
		// Keep each old address and its victory bit.
		return type == 30 || type == 31 ? 27 : type;
	}
	if ( h % 13 >= 3 )
		return -1;
	int family = ( h >> 7 ) % 4 == 0 ? 2 : x < 0 ? 0 : 1;
	const int type = family * 12 + int( ( h >> 12 ) % 12 );
	// Keep the old address and victory bit. Dry crossings never carry
	// skiffs. Lily Quay's first basin is also the review location.
	if ( type == 30 || ( x == 2 && y == 0 ) )
		return City::hasBasin( x, y ) ? 30 : 27;
	return type;
}
// XOR one deterministic value per cleared address. A replay compares
// the same set regardless of win order, without scanning it every tick.
uint64_t VictoryKey( unsigned key ) {
	return ( uint64_t( hash( key ) ) << 32 ) | hash( key ^ 0x9e3779b9u );
}
} // namespace
Procession::ReplayState Procession::Snapshot() const {
	ReplayState state;
	state.campaignDigest = campaignDigest;
	state.campaignVictories = campaignCount;
	state.reviewedMask = reviewed.to_ullong();
	state.encounter = token;
	state.isolated = int8_t( isolate );
	state.type = int8_t( selected );
	state.beat = uint8_t( round );
	state.eligible = eligible;
	state.beatSeconds = clock;
	state.pauseSeconds = pause;
	state.pressure = pressure;
	if ( selected >= 0 ) {
		state.markCm = { memory.x, memory.y, memory.z };
		state.previousCm = { previous.x, previous.y, previous.z };
	}
	return state;
}

void Procession::RestoreCampaignVictories( const VictoryBits& bits ) {
	uint64_t digest = 0;
	int count = 0;
	for ( size_t key = 0; key < bits.size(); ++key ) {
		if ( !bits.test( key ) )
			continue;
		if ( CampaignType( int( key ) ) < 0 )
			throw std::invalid_argument( "Invalid apparition victory at " + std::to_string( key ) );
		digest ^= VictoryKey( unsigned( key ) );
		++count;
	}
	silenced = bits;
	campaignDigest = digest;
	campaignCount = count;
	reviewed.reset();
	review( -1 );
}
const char* Procession::name( int i ) {
	return i < 12 ? mournerName( i ) : i < 24 ? playerName( i - 12 ) : deepName( i - 24 );
}
static_assert( Procession::types == WidowAction );
std::array<M4, 4> Procession::pose( int type, float phase ) {
	if ( type < 0 || type >= types )
		throw std::out_of_range( "apparition pose" );
	const bool reverse = phase > 1.f && varied( type );
	if ( reverse )
		phase -= 1.f;
	if ( type < 12 )
		return mournerPose( type, phase, reverse );
	if ( type < 24 )
		return playerPose( type - 12, phase, reverse );
	return deepPose( type - 24, phase, reverse );
}
V3 Procession::reviewStart( int type ) {
	if ( type < 0 || type >= types )
		throw std::out_of_range( "apparition start" );
	return type == 30 ? V3{ 2 * City::block + 2500.f, quay::berth.y, 0.f } : V3{};
}
float Procession::reviewYaw( int type ) {
	if ( type < 0 || type >= types )
		throw std::out_of_range( "apparition heading" );
	return 0.f;
}
int Procession::reviewFrames( int type ) {
	if ( type < 0 || type >= types )
		throw std::out_of_range( "apparition duration" );
	// Show the opening, the complete answer interval, and the first frame back at rest.
	return int( std::ceil( rites[type].period * 60.f ) ) + 1;
}
void Procession::load() {
	std::set<std::string> names;
	mesh = {};
	for ( int i = 0; i < types; i++ ) {
		auto& f = forms[i];
		f.start = uint32_t( mesh.indices.size() );
		auto base = mesh.vertices.size();
		if ( i < 12 )
			makeMourner( i, mesh );
		else if ( i < 24 )
			makePlayer( i - 12, mesh );
		else
			makeDeep( i - 24, mesh );
		f.count = uint32_t( mesh.indices.size() ) - f.start;
		if ( i == 2 )
			highShoulder.bind( mesh, f.start, f.count );
		if ( i == 4 )
			swarmContacts.bind( mesh, f.start, f.count );
		if ( i == 22 )
			landing.bind( mesh, base );
		if ( i == 23 )
			balcony.bind( mesh, base, f.start, f.count );
		if ( i == 30 )
			crest.bind( mesh, f.start, f.count );
		if ( i == 12 )
			teeth.bind( mesh, f.start, f.count );
		if ( i == 21 )
			pressPatch.bind( mesh, f.start, f.count );
		if ( !f.count || f.count % 3 || !names.insert( name( i ) ).second )
			throw std::runtime_error( "Invalid apparition " + std::to_string( i ) );
		const auto rest = i == 22	? courtJoints( {}, 0 )
						  : i == 23 ? galleryJoints( {}, 0 )
						  : i == 30 ? ferryJoints( {}, 0 )
						  : i == 12 ? kiln::joints( {}, 0 )
						  : i == 31 ? rook::joints( {}, 0 )
									: Fingers{};
		const auto locks = i == 23 ? galleryRest( rest ) : GalleryLocks{};
		const auto swarmPose = i == 4 ? ashJoints( {}, 0 ) : Fingers{};
		V3 unused{};
		const auto knight = i == 3 ? vow::joints( {}, 0 ) : Fingers{};
		const auto armour = i == 2 ? pillar::joints( {}, 0 ) : Fingers{};
		float r = 0;
		f.height = 0;
		for ( size_t t = f.start; t < mesh.indices.size(); t++ ) {
			auto j = mesh.indices[t];
			if ( j < base || j >= mesh.vertices.size() )
				throw std::runtime_error( name( i ) );
			auto& a = mesh.vertices[j];
			if ( !std::isfinite( simd_dot( a.p, a.p ) + simd_dot( a.n, a.n ) + simd_dot( a.c, a.c ) +
								 simd_dot( a.uv, a.uv ) ) )
				throw std::runtime_error( std::string( name( i ) ) + " invalid vertex" );
			const V3 posed = i == 3	   ? vowPoint( a.p.xyz, a.uv, knight, false )
							 : i == 2  ? pillarPoint( a.p.xyz, a.uv, armour, false )
							 : i == 4  ? ashPoint( a.p.xyz, a.uv, a.c.w, swarmPose, false, unused )
							 : i == 30 ? ferryPoint( a.p.xyz, a.uv, rest, false )
							 : i == 12 ? kilnPoint( a.p.xyz, a.uv, rest, false )
							 : i == 31 ? rookPoint( a.p.xyz, a.n.xyz, a.uv, rest, false )
							 : i == 22 ? courtPoint( a.p.xyz, a.uv, rest, false )
							 : i == 23 ? galleryPoint( a.p.xyz, a.uv, rest, locks, false )
									   : a.p.xyz;
			f.height = std::max( f.height, posed.z );
			r = std::max( r, simd_length( posed.xy ) );
		}
		// The airborne body clears the street. Keep a fixed exclusion
		// around the 58.64 cm radius of the broken vane throughout.
		f.radius = i == 31 ? 62.f : std::clamp( r * .57f, 32.f, 90.f );
	}
	fprintf( stderr, "Procession: %d apparitions, %zu triangles\n", types, mesh.indices.size() / 3 );
}
void Procession::unload() {
	swarm = {};
	swarmContacts.reset();
	vowDrive = {};
	effigy = {};
	loadedInstance = 0;
	courtier = {};
	bearing = {};
	struck = false;
	ferry = {};
	crest.reset();
	finishCrossing = false;
	dog = {};
	flight = {};
}

namespace {
// A few non-interactive tests skip time to the next reply. Always keep the
// mechanical integrators within one simulation tick, including those skips.
template <class Mechanism>
BodyLoad solve( Mechanism& organ, float dt, float phase, float effort, bool retreat ) {
	constexpr float quantum = 1.f / 120.f;
	while ( dt > quantum ) {
		organ.step( quantum, phase, effort, retreat );
		dt -= quantum;
	}
	organ.step( dt, phase, effort, retreat );
	return { organ.pressure(), organ.strain() };
}
} // namespace
void Procession::advanceLoad( Actor& actor, float dt, bool retreat, V3 player, const Receiver& recipient,
							  const weather::Coating& coating ) {
	if ( loadedInstance != actor.instance ) {
		if ( loadedInstance )
			unload();
		if ( actor.action != 2 && actor.action != 3 && actor.action != 4 && actor.action != 12 &&
			 actor.action != 22 && actor.action != 23 && actor.action != 30 && actor.action != 31 )
			return;
		loadedInstance = actor.instance;
		if ( actor.action == 22 )
			courtier = CourtDrive::parked( exchange.injuries( actor.instance ) );
	}
	if ( actor.action == 4 ) {
		const V3 local{ actor.pos.x - player.x, actor.pos.y - player.y, player.z - actor.pos.z };
		swarm.sight( local, float( ashSeconds ), round > 0 );
		swarm.bind( exchange.injuries( actor.instance ), coating, actor.yaw );
		solve( swarm, dt, stroke.phase, pressure, retreat );
		actor.load = swarm.deformation();
		if ( swarmContacts.deliver( exchange, recipient, swarm, actor, player, dt, retreat ) )
			pressure = std::min( 1.f, pressure + .174f );
		struck = !retreat && swarm.touching();
	}
	if ( actor.action == 3 ) {
		actor.load = vowDrive.advance( dt, actor.phase, vow::turn( player - actor.pos ), recipient.gloves.body,
									   retreat );
		if ( !retreat && dt > 0 && impact::pierce( exchange, recipient, vowDrive, actor ) )
			pressure = std::min( 1.f, pressure + .117f );
		struck = !retreat && vowDrive.struck();
	}
	if ( actor.action == 2 ) {
		const auto id = actor.instance;
		actor.load =
			effigy.advance( dt, actor.phase, exchange.injuries( id ), coating, ruins.pose( id ), retreat );
		if ( dt > 0.f && highShoulder.deliver( exchange, recipient, effigy, actor, ruins, retreat ) ) {
			const auto& hit = exchange.delivered().lastContact();
			pressure = std::min(
				1.f, pressure + .34f * impact::evaluate( hit, anatomy::tissue( hit.site.part ) ).body );
		}
		struck = !retreat && effigy.touching();
	}
	if ( actor.action == 12 ) {
		const auto before = exchange.delivered().count;
		actor.load = dog.advance( dt, actor.phase, player, retreat, teeth,
								  { exchange, recipient, actor.instance, actor.pos, coating } );
		if ( exchange.delivered().count != before ) {
			const auto& h = exchange.delivered().lastContact();
			pressure =
				std::min( 1.f, pressure + .31f * impact::evaluate( h, anatomy::tissue( h.site.part ) ).body );
		}
		struck = !retreat && dog.struck();
	}
	if ( actor.action == 22 ) {
		if ( dt > 0.f )
			courtier.bind( exchange.injuries( actor.instance ) );
		actor.load = solve( courtier, dt, stroke.phase, pressure, retreat );
		if ( retreat || !courtier.contacted() )
			struck = false;
		if ( dt > 0.f && landing.deliver( exchange, recipient, courtier, actor, retreat ) ) {
			pressure = std::min( 1.f, pressure + .217f );
			struck = true;
		}
	}
	if ( actor.action == 23 ) {
		const auto& damage = exchange.injuries( actor.instance );
		actor.load = bearing.advance( dt, actor.phase, pressure, retreat, damage, coating );
		if ( dt > 0.f && balcony.deliver( exchange, recipient, bearing, actor, retreat ) ) {
			const auto& hit = exchange.delivered().lastContact();
			const auto transfer = impact::evaluate( hit, anatomy::tissue( hit.site.part ) );
			pressure = std::min( 1.f, pressure + .31f * transfer.body );
		}
		struck = !retreat && bearing.struck();
	}
	if ( actor.action == 31 ) {
		const bool registered = recipient.crown.z > 0;
		const V3 sight = player + recipient.crown - actor.pos;
		// The vane has fixed yaw pi. A world-space crown offset must turn
		// with the root when converted to the same local frame as its claws.
		const V3 head{ -sight.x, -sight.y, registered ? sight.z : 164.f };
		actor.load = flight.advance( dt, stroke.phase, stroke.second, head, retreat,
									 exchange.injuries( actor.instance ), coating );
		if ( !retreat && dt > 0.f && rook::rake( exchange, recipient, flight, actor.instance, actor.pos ) )
			pressure = std::min( 1.f, pressure + .193f );
		struck = flight.struck() && !retreat;
	}
	if ( actor.action == 30 ) {
		const bool basin = City::hasBasin( int( floorf( actor.pos.x / City::block ) ),
										   int( floorf( actor.pos.y / City::block ) ) );
		ferry.sight( quay::world( player - actor.pos ) );
		actor.load =
			ferry.advance( dt, stroke.phase, pressure, retreat, exchange.injuries( actor.instance ), coating );
		if ( crest.deliver( exchange, recipient, ferry, actor, player, dt, retreat, basin ) )
			pressure = std::min( 1.f, pressure + .215f );
		struck = !retreat && ferry.struck();
	}
}

uint64_t Procession::dismissalDigest() const {
	if ( !departure )
		return 0;
	const auto& a = departure->actor;
	uint64_t key = VictoryKey( a.instance ) ^ std::bit_cast<uint64_t>( dismissalSeconds );
	for ( float v : { a.pos.x, a.pos.y, a.pos.z, a.yaw, a.phase, departure->elapsed } )
		key = ( key ^ std::bit_cast<uint32_t>( v ) ) * 1099511628211ull;
	if ( a.action == 30 )
		key ^= lastFerry.digest();
	if ( a.action == 31 )
		key ^= lastFlight.digest();
	if ( a.action == 12 )
		key ^= lastDog.digest();
	if ( a.action == 22 )
		key ^= lastCourtier.digest();
	if ( a.action == 23 )
		key ^= lastBearing.digest();
	if ( a.action == 3 || a.action == 4 ) {
		for ( int i = 0; i < 4; ++i )
			for ( float v : { a.load.pressure[i], a.load.strain[i] } )
				key = ( key ^ std::bit_cast<uint32_t>( v ) ) * 1099511628211ull;
	}
	if ( a.action == 2 )
		key ^= lastEffigy.digest();
	if ( a.action == 21 )
		key ^= lastHands.digest();
	return key;
}
uint64_t Procession::motionDigest() const {
	uint64_t active = std::rotl( settledSerial, 31 ) ^ stroke.digest() ^ pursuit.digest() ^ exchange.digest() ^
					  std::rotl( handReceiver.digest(), 23 ) ^ std::rotl( ruins.digest(), 49 );
	bool flying = false;
	for ( const auto& actor : visible )
		if ( actor.action == 4 ) {
			flying = true;
			if ( loadedInstance == actor.instance )
				active ^= std::rotl( swarm.digest(), 37 ) ^ std::rotl( swarmContacts.digest(), 9 );
		}
	if ( flying )
		active ^= std::rotl( std::bit_cast<uint64_t>( ashSeconds ), 11 );
	if ( loadedInstance && vowDrive.live() )
		active ^= std::rotl( vowDrive.digest(), 26 );
	if ( loadedInstance && effigy.live() )
		active ^= std::rotl( effigy.digest(), 12 );
	if ( !loadedInstance )
		return active;
	return active ^ ( uint64_t( loadedInstance ) * 1099511628211ull ) ^ courtier.digest() ^
		   ( struck ? 0x4f62b2bc8779231bull : 0ull ) ^ std::rotl( bearing.digest(), 17 ) ^
		   std::rotl( ferry.digest(), 31 ) ^ std::rotl( crest.digest(), 17 ) ^
		   ( uint64_t( finishCrossing ) << 37 ) ^ std::rotl( flight.digest(), 47 ) ^
		   std::rotl( dog.digest(), 53 );
}
void Procession::review( int i ) {
	if ( i < -1 || i >= types )
		throw std::out_of_range( "apparition id" );
	isolate = i;
	handReceiver.reset();
	exchange.resetEncounter();
	receiverFrame = {};
	palmFrame = {};
	ruins = {};
	unload();
	ashSeconds = 0;
	lastEffigy = {};
	lastCourtier = {};
	lastBearing = {};
	lastHands = {};
	lastFlight = {};
	lastFerry = {};
	lastDog = {};
	departure.reset();
	settledSerial = 0;
	dismissalSeconds = 0;
	stroke = {};
	pursuit.reset();
	token = selected = -1;
	round = 0;
	clock = pressure = pause = 0;
	eligible = false;
	visible.clear();
}
std::optional<combat::GuardSeat> Procession::settlement( const Registry& world ) const {
	const auto& r = intercept();
	if ( !r.confirmed( r.emitter ) || !r.channel || r.channel > pursuit.touches.size() ||
		 !r.reply.support().serial || settledSerial == r.reply.serial() || pursuit.instance != r.emitter )
		return std::nullopt;
	const auto& hit = pursuit.touches[r.channel - 1];
	const auto& pair = hit.pair;
	if ( !hit.material.valid() )
		return std::nullopt;
	const auto address = incoming().addressed;
	if ( !address || address != world.resolve( impact::nell ) || !r.source ||
		 r.source != world.resolve( r.emitter ) )
		return std::nullopt;
	if ( !pair.arrived() || hit.time != r.fraction || pair.hit.fraction != hit.time ||
		 r.reply.support().fraction != hit.time || r.station != hit.index.station ||
		 r.probe != hit.index.point || hit.material.targetCorner != pair.targetCorner ||
		 hit.material.site != pair.site || hit.material.site != r.site )
		throw std::logic_error( "Guard crossing disagrees with paid contact" );
	const combat::GuardSeat surface{ {}, hit.material, pair.receiving, pair.hit.target, address, r.emitter };
	const impact::SeatEvidence evidence{ r.reply, surface };
	const auto result = address.send( impact::SeatRequest{ r.reply.serial() } )
							.run( Context<impact::SeatEvidence>{ world, evidence } );
	if ( !result )
		throw std::logic_error( "Invalid guard settlement effect" );
	return result.value();
}
bool Procession::refreshSettlement( const Registry& world, const combat::GuardSeat& seat,
									const Receiver& endpoint ) {
	const auto bound = settlement( world );
	const auto& g = endpoint.gloves;
	if ( !bound || !bound->same( seat ) || !g.surface || g.surface != pursuit.preceding.surface ||
		 !std::isfinite( g.facing ) || seat.receiving >= g.surface->faces.size() )
		return false;
	const auto& triangle = g.surface->faces[seat.receiving];
	if ( triangle.first != seat.material.targetCorner || triangle.site != seat.impact.site )
		return false;
	for ( const auto v : triangle.v )
		if ( !std::isfinite( simd_length_squared( g.surface->at( v, g.pose ) ) ) )
			return false;
	if ( !exchange.settle( seat, endpoint ) )
		return false;
	pursuit.preceding = g;
	handReceiver.settle( endpoint );
	settledSerial = seat.impact.serial;
	return true;
}
void Procession::rememberContacts( const Receiver& r, V3 root ) {
	const auto id = exchange.recipientOf( impact::nell );
	if ( id && r.gloves.surface ) {
		receiverFrame.owner = id;
		receiverFrame.root = root;
		receiverFrame.yaw = r.gloves.facing;
		receiverFrame.skin = r.gloves.surface;
		receiverFrame.pose = r.gloves.pose;
	} else {
		receiverFrame.owner = {};
		receiverFrame.skin.reset();
	}
	palmFrame.owner = {};
	const auto owner = exchange.recipientOf( pursuit.instance );
	if ( !owner )
		return;
	for ( const auto& actor : visible )
		if ( actor.instance == pursuit.instance && actor.action == 21 ) {
			palmFrame = { owner, actor.pos, actor.yaw, actor.phase, actor.aim, actor.load };
			break;
		}
}
void Procession::environment( const Registry& world, const physics::Arrival& a,
							  std::span<const physics::Probe> sites, const Receiver& r, V3 root,
							  const impact::Injuries& player ) {
	const auto owner = exchange.recipientOf( a.instance );
	if ( !impact::currentSite( world, owner, a, sites ) )
		return;
	auto solved = a;
	const bool canFit = !a.chart && a.cause == physics::Arrival::Cause::Dynamic && a.recipientJ > 0 &&
						a.dissipatedJ > a.slidingJ && simd_dot( a.normal, a.relativeMps ) < 0 &&
						exchange.ready();
	if ( a.instance == impact::nell ) {
		const auto& prior = receiverFrame;
		if ( canFit && prior.owner == owner && prior.skin && prior.skin == r.gloves.surface )
			solved = combat::arrivalSurface( a, *prior.skin, { prior.root, prior.yaw, prior.pose },
											 { root, r.gloves.facing, r.gloves.pose } );
		exchange.environment( world, solved, player );
		return;
	}
	// Suspended links own local response. Do not also kick a mobile base.
	if ( pursuit.instance != a.instance || a.part >= 14 )
		return;
	const int hand = a.part / 7;
	for ( const auto& actor : visible ) {
		if ( actor.instance != a.instance || actor.action != 21 )
			continue;
		const auto material = [&]( const auto& sample ) {
			const bool second = sample.phase > 1.f;
			return applause::ContactSkin::Palm{
				applause::flight( hand, sample.phase - float( second ), second, sample.aim ),
				applause::articulate( sample.aim ), sample.load };
		};
		const bool continuous = palmFrame.owner == owner && exchange.ready();
		const auto high = material( actor );
		const auto low = continuous ? material( palmFrame ) : high;
		if ( canFit && continuous && pressPatch.skin.surface && pressPatch.skin.envelopes )
			solved = combat::fitArrivalPalm( a, hand, low, high, ( *pressPatch.skin.surface )[hand],
											 ( *pressPatch.skin.envelopes )[hand], palmFrame.root,
											 palmFrame.yaw, actor.pos, actor.yaw );
		const auto receipt = exchange.environment( world, solved, player );
		if ( receipt && simd_any( receipt.impulseNs != V3{} ) ) {
			const auto pivot = [&]( const auto& arm, V3 origin, float yaw ) {
				const V3 centre = simd_mul( arm.frame, simd_make_float4( applause::palm( hand ), 1.f ) ).xyz;
				return combat::worldPoint( centre, origin - actor.pos, yaw );
			};
			const auto end = pivot( high, actor.pos, actor.yaw );
			const auto start = continuous ? pivot( low, palmFrame.root, palmFrame.yaw ) : end;
			const auto centre = applause::lerp( start, end, a.fraction );
			pursuit.drive.support[hand].afterSolve( receipt.serial, hand, receipt.impulseNs,
													( a.worldCm - actor.pos ) - centre );
		}
		return;
	}
}
void Procession::step( float dt, V3 p, const Receiver& recipient, const weather::Residents* residents,
					   const City* world, const combat::Cover* cover, const Registry* entities ) {
	const auto binding = exchange.bind( entities );
	collectContacts( dt, p, recipient, residents, world, cover );
	if ( dt > 0 )
		exchange.finishFlights();
}
void Procession::collectContacts( float dt, V3 p, const Receiver& recipient,
								  const weather::Residents* residents, const City* world,
								  const combat::Cover* cover ) {
	// Read only the last completed surface step. The current pose can
	// enter the water without feeding back into its own integration.
	auto surface = [residents]( uint32_t id ) -> const weather::Coating& {
		static constexpr weather::Coating dry{};
		return residents ? residents->surface( id ) : dry;
	};
	if ( !std::isfinite( simd_dot( recipient.crown, recipient.crown ) ) )
		throw std::invalid_argument( "Non-finite contact position" );
	for ( auto m : { recipient.gloves.near, recipient.gloves.far } ) {
		auto n = simd_length_squared( m.axis );
		if ( !std::isfinite( n + simd_length_squared( m.origin ) ) ||
			 ( n != 0 && std::abs( n - 1.f ) > .001f ) )
			throw std::invalid_argument( "Invalid cuff frame" );
	}
	if ( recipient.gloves.near.present() != recipient.gloves.far.present() )
		throw std::invalid_argument( "Incomplete cuff set" );
	for ( auto site : recipient.gloves.centres() )
		if ( !std::isfinite( simd_dot( site, site ) ) )
			throw std::invalid_argument( "Non-finite glove position" );
	if ( dt < 0 || dt > 60 || !std::isfinite( dt ) || !std::isfinite( simd_dot( p, p ) ) ||
		 std::abs( p.x ) > City::width * .5f + 1 || std::abs( p.y ) > City::depth * .5f + 1 )
		throw std::invalid_argument( "apparition step" );
	// The previous committed batch and visible set still refer to the
	// same instance. Consume them before sampling the next moving pair.
	exchange.begin(
		recipient, p, dt,
		[&]( uint32_t id, combat::AnchorResponse& root ) {
			if ( exchange.returns().loaded() )
				for ( const auto& actor : visible )
					if ( actor.instance == id ) {
						root.kick( exchange.returns(), id, rites[actor.action].base, actor.pos,
								   forms[actor.action].radius );
						break;
					}
			if ( root.active() )
				root.advance( dt, [&]( V3 from, V3 to, float radius ) {
					return world ? world->collide( from, to, radius ) : to;
				} );
		},
		cover, { stroke.instance, departure ? departure->actor.instance : 0u, stroke.interrupted } );
	if ( dt > 0 && exchange.changedOwner() )
		pursuit.reset();
	if ( dt > 0 && !exchange.sampling() )
		handReceiver.reset();
	ruins.advance( dt, highShoulder.support(), exchange );
	ashSeconds = std::fmod( ashSeconds + dt, 8.0 );
	visible.clear();
	if ( departure ) {
		const double duration = departure->actor.action == 30 ? quay::passageSeconds : dismissalTicks / 120.;
		dismissalSeconds += dt;
		auto& a = departure->actor;
		if ( a.action == 4 ) {
			a.load.strain.w = float( ashSeconds );
			a.load.impairment = carrion::impairment( exchange.injuries( a.instance ) );
			a.load.loss = carrion::weatherLoad( surface( a.instance ), a.yaw );
		}
		if ( a.action == 22 )
			a.load = solve( lastCourtier, dt, a.phase, 0, true );
		const float end = a.phase > 1.f ? 2.f : 1.f;
		if ( a.action == 21 ) {
			lastHands.advance( a.aim, dt, a.phase > 1 ? a.phase - 1 : a.phase, a.phase > 1, V3{}, true, 0.f,
							   &exchange.injuries( a.instance ) );
			a.load = lastHands.deformation();
		}
		if ( a.action == 30 )
			a.load = lastFerry.advance( dt, a.phase, 0, false, exchange.injuries( a.instance ),
										surface( a.instance ) );
		if ( a.action != 22 && a.action != 30 )
			a.phase = std::min( end, a.phase + .35f * dt / rites[a.action].window );
		if ( a.action == 12 )
			a.load =
				lastDog.retire( dt, a.phase, teeth, exchange.injuries( a.instance ), surface( a.instance ) );
		if ( a.action == 23 )
			a.load = lastBearing.advance( dt, a.phase, 0, true, exchange.injuries( a.instance ),
										  surface( a.instance ) );
		if ( a.action == 2 )
			a.load = lastEffigy.advance( dt, a.phase, exchange.injuries( a.instance ), surface( a.instance ),
										 ruins.pose( a.instance ), true );
		if ( a.action == 31 )
			a.load = lastFlight.advance( dt, a.phase - ( end - 1.f ), end == 2.f, lastFlight.previousHead, true,
										 exchange.injuries( a.instance ), surface( a.instance ) );
		if ( dismissalSeconds >= duration || simd_distance( p, a.pos ) > 3800 ) {
			exchange.dismiss( a.instance );
			departure.reset();
		} else
			departure->elapsed = std::min( float( dismissalSeconds / duration ), std::nextafter( 1.f, 0.f ) );
	}
	pause = std::max( 0.f, pause - dt );
	int found = -1, id = -1;
	float best = 950;
	auto consider = [&]( int key, int type, V3 position ) {
		if ( type == 30 ? p.z < -80.f : fabsf( p.z - position.z ) > 95.f )
			return;
		position.xy += exchange.offset( 240001u + uint32_t( key ) );
		float d = simd_length( p - position );
		if ( d > 4700 )
			return;
		auto f = forms[type];
		// Glass Tide and the unattached mourner face the viewer. Planted feet, plinths
		// and hanging mounts keep their authored orientation throughout.
		float yaw = type == 24 || type == 21 ? atan2f( p.y - position.y, p.x - position.x ) : 3.14159265f;
		visible.push_back( { f.start, f.count, position, yaw, name( type ), 0, 240001u + uint32_t( key ) } );
		visible.back().action = type;
		if ( type == 2 ) {
			auto& a = visible.back();
			a.load = pillar::parked( exchange.injuries( a.instance ), ruins.pose( a.instance ) );
		}
		if ( type == 12 )
			visible.back().load = kiln::parked( exchange.injuries( visible.back().instance ) );
		if ( type == 23 )
			visible.back().load = GalleryLoad::parked( exchange.injuries( visible.back().instance ) );
		if ( type == 22 ) {
			const auto& damage = exchange.injuries( visible.back().instance );
			if ( damage.active() ) {
				const auto parked = CourtDrive::parked( damage );
				visible.back().load = { parked.pressure(), parked.strain() };
			}
		}
		if ( type == 31 )
			rook::innervate( visible.back().load, exchange.injuries( visible.back().instance ) );
		if ( type == 21 )
			applause::bindInjury( visible.back().aim, exchange.injuries( visible.back().instance ) );
		// A resting flight shares the same damage and weather history.
		if ( type == 4 ) {
			auto& a = visible.back();
			a.phase = 1.f + float( ashSeconds * .125 );
			a.load = carrion::resting( exchange.injuries( a.instance ), surface( a.instance ), a.yaw );
		}
		if ( type == 30 && !quay::onDeck( quay::world( p - position ) ) )
			return;
		if ( d < best ) {
			best = d;
			found = type;
			id = key;
			centre = position;
		}
	};
	if ( isolate >= 0 ) {
		if ( !reviewed.test( isolate ) )
			consider( 300000 + isolate, isolate,
					  isolate == 30 ? quay::berth + V3{ 2 * City::block, 0, 0 } : V3{ 640, 0, 0 } );
	} else {
		int cx = int( floorf( p.x / City::block ) ), cy = int( roundf( p.y / City::block ) );
		const bool sewer = p.z < -900.f;
		for ( int y = cy - 1; y <= cy + 1; y++ )
			for ( int x = cx - 1; x <= cx + 1; x++ ) {
				if ( x < -200 || x >= 200 || y < -150 || y >= 150 )
					continue;
				int key = ( y + 150 ) * 400 + x + 200 + ( sewer ? crossings : 0 );
				if ( silenced.test( key ) )
					continue;
				int type = CampaignType( key );
				if ( type < 0 )
					continue;
				V3 origin = { x * City::block, y * City::block, 0 };
				consider( key, type,
						  origin + ( type == 30 ? quay::berth
									 : sewer	? V3{ 2860, 2500, -1024 }
												: V3{ 2500, 0, 0 } ) );
			}
	}
	if ( id != token ) {
		handReceiver.reset();
		exchange.select( id < 0 ? 0 : 240001u + uint32_t( id ) );
		token = id;
		selected = found;
		clock = 0;
		round = 0;
		pursuit.misses = 0;
		memory = previous = p;
	}
	eligible = false;
	pressure = std::max( 0.f, pressure - .055f * dt );
	pursuit.release( dt );
	auto inherit = [&]( Actor& actor ) {
		actor.phase = stroke.frame();
		advanceLoad( actor, dt, stroke.interrupted, p, recipient, surface( actor.instance ) );
		if ( actor.action == 21 && pursuit.instance == actor.instance ) {
			actor.yaw = pursuit.yaw;
			if ( stroke.interrupted )
				pursuit.drive.advance( pursuit.aim, dt, stroke.phase, stroke.second, V3{}, true, 0.f,
									   &exchange.injuries( actor.instance ) );
			actor.aim = pursuit.aim;
			actor.load = pursuit.drive.deformation();
		}
		if ( dt > 0 && exchange.sampling() ) {
			if ( actor.action == 2 )
				highShoulder.receive( exchange, recipient, actor, exchange.injuries( actor.instance ) );
			if ( actor.action == 22 )
				landing.receive( exchange, recipient, actor );
			if ( actor.action == 23 )
				balcony.receive( exchange, recipient, actor, bearing );
			if ( actor.action == 12 )
				kiln::receiveCast( exchange, recipient, actor.instance, actor.pos,
								   kiln::joints( actor.load, actor.phase ), teeth );
			if ( actor.action == 21 )
				handReceiver.advance( exchange, recipient, actor, stroke.phase, stroke.second, pressPatch.skin,
									  pursuit.instance == actor.instance ? &pursuit.drive : nullptr,
									  &pursuit.sweep, p );
			if ( actor.action == 3 )
				impact::receiveVow( exchange, recipient, actor );
			if ( actor.action == 31 )
				rook::receive( exchange, recipient, actor );
		}
	};
	auto releaseStroke = [&] {
		if ( dog.running ) {
			// Once the hind pair has loaded, let the miss and return
			// finish in forward time. Interrupting closes the bite.
			const float t = kiln::seconds( stroke.phase );
			if ( t >= 1.46f ) {
				stroke.interrupted = true;
				if ( t + dt >= kiln::period )
					stroke = {};
				else
					stroke.phase = kiln::phaseAt( t + dt );
			} else
				stroke.release( dt, kiln::first );
		} else if ( vowDrive.live() ) {
			// Keep the first lifted shoe moving through the transfer. On
			// interruption an unsighted stroke can finish but cannot hit.
			if ( stroke.phase < .157f )
				stroke.release( dt, vow::period - vow::window );
			else {
				stroke.interrupted = true;
				stroke.phase += dt / vow::period;
				if ( stroke.phase >= 1.f )
					stroke = {};
			}
		} else if ( effigy.live() ) {
			// Once the rear toe leaves the stone, finish the step
			// through a miss even if Nell turns away. An interrupted
			// answer cannot reopen contact when she comes back.
			if ( stroke.phase >= .172f ) {
				stroke.interrupted = true;
				stroke.phase += dt / pillar::period;
				if ( stroke.phase >= 1.f )
					stroke = {};
			} else
				stroke.release( dt, pillar::period - pillar::window );
		} else if ( ferry.live() || finishCrossing ) {
			// Once the oar has marked the water, the breaker must travel
			// forward, even if the bridge is vacated for a single tick.
			finishCrossing = stroke.interrupted = true;
			stroke.phase += dt * ( stroke.phase < .65f ? .65f / ( quay::callSeconds - quay::replySeconds )
													   : .35f / quay::replySeconds );
			if ( stroke.phase >= 1.f )
				stroke = {};
		} else if ( swarm.inFlight() ) {
			// A committed rush flies through a lost target and cannot
			// rewind into a second contact on rapid re-entry.
			stroke.interrupted = true;
			const auto& call = rites[4];
			stroke.phase +=
				dt * ( stroke.phase < .65f ? .65f / ( call.period - call.window ) : .35f / call.window );
			if ( stroke.phase >= 1.f )
				stroke = {};
		} else if ( bearing.committed() ) {
			// A fall already in progress finishes against the paving.
			// Losing the receiver closes this reach even after re-entry.
			stroke.interrupted = true;
			stroke.phase +=
				dt * ( stroke.phase < .65f ? .65f / ( fall::period - fall::window ) : .35f / fall::window );
			if ( stroke.phase >= 1.f )
				stroke = {};
		} else if ( courtier.committed() ) {
			// An escaped ratchet cannot rewind when Nell steps away.
			// Preserve the entire missed bow, then seat the next winding.
			stroke.interrupted = true;
			stroke.phase +=
				dt * ( stroke.phase < .65f ? .65f / ( court::period - court::window ) : .35f / court::window );
			if ( stroke.phase >= 1.f )
				stroke = {};
		} else if ( flight.active && stroke.phase >= .237f ) {
			// A bird already committed cannot fly backwards or rewind its
			// wingbeat when the receiver leaves and immediately re-enters.
			stroke.interrupted = true;
			stroke.phase += dt * ( stroke.phase < .65f ? .65f / rook::first : .35f / rook::reply );
			if ( stroke.phase >= 1.f )
				stroke = {};
		} else {
			stroke.release( dt, flight.active ? 1.9f : .52f );
		}
		if ( !stroke.instance ) {
			pursuit.reset();
			if ( loadedInstance )
				unload();
		}
		for ( auto& actor : visible )
			if ( actor.instance == stroke.instance )
				inherit( actor );
	};
	if ( selected < 0 || pause > 0 ) {
		releaseStroke();
		return;
	}
	// Exhausted vitality interrupts the current offer. Keep advancing
	// recovery, yielding and world motion without awarding a victory.
	if ( exchange.injuries( 240001u + uint32_t( token ) ).depleted() ) {
		clock = 0;
		memory = previous = p;
		releaseStroke();
		return;
	}
	if ( selected == 3 && vowDrive.live() &&
		 ( stroke.interrupted || ( stroke.phase >= .65f && clock < vow::period - vow::window ) ) ) {
		// An early reply spends this offer. Preserve the new approach
		// mark and finish gathering the feet before the next call.
		previous = p;
		releaseStroke();
		return;
	}
	if ( stroke.interrupted &&
		 ( ( selected == 30 && finishCrossing ) || ( selected == 12 && dog.running ) ||
		   ( selected == 23 && bearing.committed() ) || ( selected == 22 && courtier.committed() ) ||
		   ( selected == 4 && swarm.inFlight() ) ) ) {
		memory = previous = p;
		releaseStroke();
		return;
	}
	if ( selected == 2 && effigy.live() && stroke.interrupted ) {
		memory = previous = p;
		releaseStroke();
		return;
	}
	if ( selected == 31 && flight.active &&
		 ( stroke.interrupted || ( stroke.phase >= .65f && clock < rook::first ) ) ) {
		// An early answer reserves a full landing interval. The next
		// takeoff keeps its normal preparation and strike duration.
		releaseStroke();
		return;
	}
	auto rule = rites[selected];
	clock += dt;
	float speed = dt > 0 ? simd_length( p - previous ) / dt : 0;
	previous = p;
	if ( clock >= rule.period ) {
		clock = fmodf( clock, rule.period );
		if ( selected == 21 )
			pursuit.misses ^= 1;
		memory = p;
		pressure = std::min( 1.f, pressure + .38f );
		if ( pressure > .95f ) {
			round = 0;
			pause = 1.3f;
			pressure = .72f;
		}
	}
	const auto instance = 240001u + uint32_t( token );
	if ( pause > 0 ) {
		releaseStroke();
		return;
	}
	{
		stroke.advance( instance, clock, rule.period - rule.window, rule.window,
						varied( selected ) && ( ( round + ( selected == 21 ? pursuit.misses : 0 ) ) % 2 ), dt );
		if ( selected == 21 && !stroke.interrupted ) {
			const auto penalty = pursuit.advanceBound(
				instance, stroke.phase, stroke.second, p - centre, dt, recipient.parryTarget, recipient.crown,
				&pressPatch, recipient.gloves, &exchange.injuries( instance ),
				handReceiver.ordered( exchange, recipient, pressPatch.skin, centre, p, stroke.phase, dt,
									  impact::palmContact( exchange, recipient, stroke.second, centre ) ) );
			pressure = std::min( 1.f, pressure + penalty );
		} else if ( selected != 21 )
			pursuit.reset();
		for ( auto& actor : visible )
			if ( actor.instance == instance )
				inherit( actor );
		// Contact constraints belong to this local integration interval.
		// A return, a spent command or a quiet receiver can all carry a
		// load. Close it after both possible transfers, even off camera.
		if ( dt > 0 && selected == 21 && pursuit.instance == instance && !stroke.interrupted )
			pursuit.finishSupport();
	}
	if ( clock < rule.period - rule.window )
		return;
	float before = simd_length( memory - centre );
	switch ( action( selected, round ) ) {
		case Still:
			eligible = speed < 7;
			break;
		case Cross:
			eligible = fabsf( p.y - memory.y ) > 56;
			break;
		case Approach:
			eligible = best + 52 < before;
			break;
		case Withdraw:
			eligible = best > before + 52;
			break;
		case Near:
			eligible = best < 310;
			break;
		case Far:
			eligible = best > 520;
			break;
		case Move:
			eligible = speed > 64;
			break;
		case East:
			eligible = p.y > centre.y + 38;
			break;
		case West:
			eligible = p.y < centre.y - 38;
			break;
		case Centre:
			eligible = fabsf( p.y - centre.y ) < 45;
			break;
		default:
			eligible = true;
	}
	for ( auto& v : visible )
		if ( v.instance == instance )
			v.glow = eligible ? 1.f : .35f;
}
bool Procession::interact( V3 p ) {
	if ( selected < 0 || pause > 0 || !eligible || !( simd_distance( p, centre ) <= 950 ) )
		return false;
	if ( selected == 30 && ( !quay::onDeck( quay::world( p - centre ) ) || p.y >= centre.y - 38.f ) )
		return false;
	eligible = false;
	clock = 0;
	memory = p;
	if ( ++round >= rites[selected].beats ) {
		if ( isolate >= 0 )
			reviewed.set( isolate );
		else {
			silenced.set( token );
			campaignDigest ^= VictoryKey( token );
			++campaignCount;
		}
		const auto claimed = 240001u + uint32_t( token );
		auto actor = std::find_if( visible.begin(), visible.end(),
								   [&]( const Actor& a ) { return a.instance == claimed; } );
		if ( actor == visible.end() )
			throw std::logic_error( "Missing answered apparition" );
		if ( selected == 2 || selected == 3 || selected == 4 || selected == 12 || selected == 19 ||
			 selected == 21 || selected == 22 || selected == 23 || selected == 30 || selected == 31 ) {
			dismissalSeconds = 0;
			if ( selected == 2 )
				lastEffigy = effigy;
			if ( selected == 12 )
				lastDog = dog;
			if ( selected == 30 ) {
				lastFerry = ferry;
				lastFerry.accept( quay::world( p - actor->pos ) );
			}
			if ( selected == 31 )
				lastFlight = flight;
			if ( selected == 22 )
				lastCourtier = courtier;
			if ( selected == 23 )
				lastBearing = bearing;
			if ( selected == 21 )
				lastHands = pursuit.drive;
			if ( departure )
				exchange.dismiss( departure->actor.instance );
			departure.emplace( Afterimage{ std::move( *actor ), 0 } );
			departure->actor.glow = 0;
		} else
			exchange.dismiss( claimed );
		visible.erase( actor );
		exchange.select( 0 );
		unload();
		pursuit.reset();
		round = 0;
		stroke = {};
		selected = token = -1;
		pressure = 0;
	}
	return true;
}
void Procession::RegisterContact( Cast& cast ) const {
	for ( const auto& actor : visible )
		if ( actor.action == 2 && actor.load.loss.x == 1.f )
			pillar::blockRuins( cast, actor );
	// The moving bodies own contact. Never add an invisible plinth.
	if ( selected == 12 ) {
		const auto key = 240001u + uint32_t( token );
		for ( const auto& actor : visible ) {
			if ( actor.instance != key )
				continue;
			const auto pose = kiln::joints( actor.load, actor.phase );
			auto body = [&]( int chart, float below, float radius, float height ) {
				const V3 p = kiln::site( pose, chart );
				cast.AddApparition( actor.pos + V3{ -p.x, -p.y, p.z - below }, radius, height, actor.instance, uint16_t( chart ) );
			};
			body( 1, 27.f, 26.f, 54.f );
			body( 2, 16.f, 18.f, 34.f );
			for ( int i : { 11, 15, 19, 23 } )
				body( i, kiln::shoe, 9.f, 11.f );
		}
		return;
	}
	if ( selected == 4 )
		return;
	if ( selected == 23 ) {
		const auto key = 240001u + uint32_t( token );
		for ( const auto& actor : visible ) {
			if ( actor.instance != key )
				continue;
			// Only the planted supports obstruct travel. The suspended
			// reaching hand meets the moving receiving stations.
			const auto pose = galleryJoints( actor.load, actor.phase );
			uint16_t station = 0;
			for ( const auto& pad : pose.pad ) {
				station += 2;
				if ( pad.front.w < 1.f )
					cast.AddApparition( actor.pos + fall::world( pad.front.xyz ) - V3{ 0, 0, 18 }, 12.f, 24.f, actor.instance, station - 1 );
				if ( pad.centre.w < 1.f )
					cast.AddApparition( actor.pos + fall::world( pad.centre.xyz ) - V3{ 0, 0, 8 }, 9.f, 16.f, actor.instance, station );
			}
		}
		return;
	}
	if ( selected == 22 ) {
		const auto key = 240001u + uint32_t( token );
		for ( const auto& actor : visible ) {
			if ( actor.instance != key )
				continue;
			const auto pose = court::courtPose( actor.load, actor.phase, 0.f );
			// Only the rolling gear occupies the ground here. The moving
			// face and chest meet Nell through the contact exchange.
			uint16_t station = 0;
			for ( float side : { -1.f, 0.f, 1.f } ) {
				cast.AddApparition( actor.pos + court::world( V3{ pose.travel + 58.f, 50.f * side, 0 } ), 24.f,
									48.f, actor.instance, ++station );
				cast.AddApparition( actor.pos + court::world( V3{ pose.travel - 84.f, 43.f * side, 0 } ), 16.f,
									32.f, actor.instance, ++station );
			}
		}
		return;
	}
	if ( selected == 3 ) {
		const auto key = 240001u + uint32_t( token );
		for ( const auto& actor : visible ) {
			if ( actor.instance != key )
				continue;
			const auto pose = vow::joints( actor.load, actor.phase );
			for ( auto link : { vow::RightFoot, vow::LeftFoot } ) {
				const auto heel = vow::site( pose, link, V3{ 0, 0, -18 } );
				const auto toe =
					vow::site( pose, link == vow::RightFoot ? vow::RightToe : vow::LeftToe, V3{ 7, 0, -3 } );
				cast.AddApparition( actor.pos + vow::turn( heel ), 14.f, 31.f, actor.instance, uint16_t( link == vow::RightFoot ? 1 : 3 ) );
				cast.AddApparition( actor.pos + vow::turn( toe ), 12.f, 14.f, actor.instance, uint16_t( link == vow::RightFoot ? 2 : 4 ) );
			}
		}
		return;
	}
	if ( selected == 2 ) {
		// Each boot blocks at the current pose. Keep the aisle behind
		// the effigy open when it has moved past the memorial site.
		const auto key = 240001u + uint32_t( token );
		for ( const auto& actor : visible ) {
			if ( actor.instance != key )
				continue;
			const auto pose = pillar::joints( actor.load, actor.phase );
			for ( int i : { 21, 24 } ) {
				const auto ankle = pose.link[i].shift.xyz;
				const auto foot = actor.pos + V3{ -ankle.x, -ankle.y, ankle.z - 14.f };
				cast.AddApparition( foot, 15.f, 29.f, actor.instance, uint16_t( i ) );
			}
		}
		return;
	}
	if ( selected < 0 || selected == 30 )
		return;
	const auto& body = forms[selected];
	cast.AddApparition( centre, body.radius, body.height, 240001u + uint32_t( token ), 1 );
}
ReplyCue Procession::replyCue() const {
	if ( selected < 0 )
		return {};
	const auto rule = rites[selected];
	const bool open = pause <= 0 && clock >= rule.period - rule.window;
	V2 source = centre.xy;
	// Night Assize faces -X. Its first suspended pan is at local -Y,
	// world +Y. Keep the stereo source at the requested pan's bind axis.
	if ( selected == 19 )
		source.y += action( selected, round ) == East ? 102.f : -102.f;
	return { 240001u + uint32_t( token ), source, open, eligible };
}
EncounterCue Procession::prompt() const {
	if ( selected < 0 )
		return {};
	constexpr const char* labels[] = { "Hold still",
									   "Move sideways",
									   "Approach",
									   "Draw back",
									   "Move close",
									   "Keep your distance",
									   "Keep moving",
									   "South of the echo",
									   "North of the echo",
									   "Wait for the light",
									   "",
									   "Stand on the street centreline" };
	const auto sign = action( selected, round );
	const char* instruction = pause > 0 ? "Echo lost" : eligible ? "E   Answer" : labels[sign];
	if ( selected == 21 && !eligible && pause <= 0 )
		instruction = "F   Parry    ·    Draw back";
	return { name( selected ), instruction, round + 1, rites[selected].beats, true };
}
std::string Procession::status() const {
	return prompt().text();
}
} // namespace orra
