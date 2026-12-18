#include "Game/Enemies/Cast.hpp"
#include "Game/Combat/EncounterContact.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <stdexcept>

using namespace orra;
using namespace orra::impact;
namespace {
constexpr uint32_t actor = 23125;
constexpr V3 x{ 1, 0, 0 }, y{ 0, 1, 0 }, z{ 0, 0, .5f };
const V3 p = combat::startCm + .25f * ( combat::endCm - combat::startCm );
void require( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}

// The same moving vertex crosses two distinct rigid charts on the same
// equipment. The point on the moving material is identical in both hits.
// The charts differ by 0.5 cm, inside the previous support merge radius.
struct Entry {
	combat::SurfacePair pair;
	Trace track;
	combat::MaterialCrossing material;
	Location site{ p, y, 0 };
	Entry( const DirectedSpan& chart, uint32_t offset, bool stopShort = false ) {
		const V3 v = 4.f * y - .5f * x;
		combat::FaceMotion moving{}, fixed{};
		const V3 rest[]{ p, p + x + 4.f * y, p + z + 4.f * y };
		const auto face = std::find_if( chart.faces.begin(), chart.faces.end(),
										[&]( const auto& f ) { return f.first == offset; } );
		require( face != chart.faces.end(), "Missing submitted face" );
		for ( int i = 0; i < 3; ++i ) {
			moving.from[i] = rest[i] + v;
			moving.to[i] = stopShort ? rest[i] + .0625f * v : rest[i] - v;
			fixed.from[i] = fixed.to[i] = chart.bind( face->v[i] );
		}
		const auto h = combat::closingFaceEntry( moving, fixed );
		if ( stopShort && offset == 3 ) {
			require( h.fraction > 1.f, "Control touched active geometry" );
			return;
		}
		require( h.fraction < 1.f && h.source.x > .999f, "Missing moving corner crossing" );
		pair = { h, 0, uint32_t( face - chart.faces.begin() ), 0, offset, anatomy::Carried };
		const auto a = combat::weighted( moving, h.source ), b = combat::weighted( fixed, h.target );
		track = { a.from, a.to };
		material = { { a.from - b.from, a.to - b.to }, {}, h.normal, b.from, offset, anatomy::Carried };
		site.bindCm = combat::combine( rest, h.source );
	}
};

struct ScenePair {
	Registry world;
	Exchange exchange;
	Exchange::Binding binding = exchange.bind( &world );
	Receiver r{};
	DirectedSpan chart;
	Entity attach( uint32_t id ) {
		const auto next = world.create();
		require( world.bind( id, next ), "Missing test owner" );
		attachContact( world, next, id );
		return next;
	}
	void replace( uint32_t id ) {
		const auto old = world.resolve( id );
		world.destroy( old );
		require( attach( id ) != old, "Generation did not change" );
	}
	explicit ScenePair( float trim = 0.f, bool active = true, bool available = true ) {
		attach( nell );
		attach( actor );
		exchange.select( actor );
		// Only the distinct-contact cases put a second face in the path.
		const auto q = p + ( trim == 0.f ? 8.f * x : trim * y );
		chart.points = { q - x - z,			  q + x - z,		   q + z,
						 combat::startCm - z, combat::startCm + z, combat::endCm - z };
		chart.faces = { { { 0, 1, 2 }, 0, 0 }, { { 3, 4, 5 }, 3, 1 } };
		chart.index.fit( chart.faces, chart );
		auto skin = std::make_shared<combat::ReceivingSkin>();
		for ( const auto& f : chart.faces )
			skin->faces.push_back( { { f.v[0], f.v[1], f.v[2] }, f.first, f.site } );
		skin->activeSpan = DirectedSpan::fit( chart );
		require( skin->activeSpan->faces.size() == 1 && skin->activeSpan->faces.front().first == 3,
				 "Lost active face" );
		r.gloves.surface = skin;
		r.gloves.posed = true;
		r.gloves.near = { -50.f * x, y, x };
		r.gloves.far = { -80.f * x, y, x };
		r.gloves.pose.carried = r.frame[anatomy::bone( anatomy::Carried )] = matrix_identity_float4x4;
		for ( unsigned i = 0; i <= combat::spans; ++i )
			r.gloves.body.put( applause::Receipt::Edging,
							   applause::lerp( combat::startCm, combat::endCm, float( i ) / combat::spans ),
							   combat::tipRadiusCm, anatomy::Carried );
		r.action = { combat::Command::Cut, 31, false };
		for ( int i = 0; i < 2; ++i )
			quiet();
		if ( !available )
			r.gloves.body.unavailable = 1u << anatomy::Carried;
		r.action.contact = active;
		begin();
	}
	void begin() { exchange.begin( r, {}, SimulationTick ); }
	void quiet() {
		begin();
		exchange.direct( r, actor, []( auto& ) {}, []( unsigned ) { return Exchange::Surface{}; } );
	}
	bool claim( const Entry& e ) { return exchange.paired( r, actor, e.pair ); }
	bool arrive( const Entry& e ) {
		const auto w = exchange.palm( { e.pair.hit.fraction, 0, e.pair.sourceCorner, e.track }, 0 );
		const auto frame = matrix_identity_float3x3;
		return exchange.commit( r, palmShape( applause::Stroke::Slap ), w, e.site,
								applause::anatomy( e.site.part ), false, &frame, &e.material );
	}
	const Event* direct( const Entry& e ) {
		return exchange.direct(
			r, actor,
			[&]( auto& scan ) {
				if ( scan.armed() )
					scan.indexed( e.pair, e.track, e.material );
			},
			[&]( unsigned ) {
				return Exchange::Surface{ e.site, applause::anatomy( e.site.part ), matrix_identity_float3x3 };
			} );
	}
	void shared( unsigned index, bool active ) const {
		require( exchange.delivered().count == 1, "Wrong count of arrivals" );
		const auto& h = exchange.delivered().lastContact();
		const auto& e = exchange.returns().begin()[index];
		require( h.valid() && e.hit.valid() && h.serial == e.hit.serial && h.source == actor &&
					 h.recipient == nell && e.hit.source == nell && e.hit.recipient == actor &&
					 h.share.active() && e.hit.share.active(),
				 "Split pair identity" );
		require( h.contact.fraction == e.hit.contact.fraction &&
					 simd_all( h.contact.pointCm == e.hit.contact.pointCm ) &&
					 simd_all( h.contact.velocityMps == -e.hit.contact.velocityMps ),
				 "Different physical witnesses" );
		const auto in = evaluate( h, anatomy::tissue( h.site.part ) ).transfer;
		const auto& out = e.response.transfer;
		auto free = h;
		free.share = {};
		const auto budget =
			solvePair( free, anatomy::tissue( h.site.part ), applause::anatomy( e.hit.site.part ) );
		require( in.slideNs > 0.f && simd_length_squared( in.impulseNs + out.impulseNs ) < 1.e-8f &&
					 in.normalNs == budget.normalNs && in.energyJ + out.energyJ == budget.energyJ,
				 "Pair paid twice or lost load" );
		require( !h.stroke && e.hit.stroke == ( active ? r.action.stroke : 0u ) &&
					 e.reply().serial() == ( active ? h.serial : 0u ) &&
					 e.hit.shape.action == ( active ? Action::Slice : Action::Graze ),
				 "Wrong stroke owner" );
	}
};
void same( uint32_t rebind = 0 ) {
	ScenePair s;
	const Entry edge( s.chart, 3 );
	require( edge.pair.hit.fraction == .5f && s.claim( edge ) && s.arrive( edge ), "Missing common contact" );
	require( !s.direct( edge ) && !s.arrive( edge ) && s.exchange.returns().size() == 1,
			 "Replayed paired arrival" );
	s.shared( 0, true );
	Injuries wearer;
	const auto reply = s.exchange.returns().begin()->reply();
	const auto& h = s.exchange.delivered().lastContact();
	require( wearer.confirm( reply ) && !wearer.confirm( reply ) &&
				 wearer.receive( h, anatomy::tissue( h.site.part ) ).effective() &&
				 !wearer.receive( h, anatomy::tissue( h.site.part ) ).effective(),
			 "Shared serial swallowed or replayed an endpoint" );
	// A new incoming pass with the same command still gets passive work.
	if ( rebind )
		s.replace( rebind );
	s.quiet();
	s.begin();
	require( !s.claim( edge ) && s.arrive( edge ) && !s.direct( edge ) && s.exchange.returns().size() == 1,
			 "Spent command cancelled passive contact" );
	s.shared( 0, false );
}
void separate( float offset, bool includeDirected ) {
	ScenePair s( offset );
	const Entry trim( s.chart, 0, !includeDirected ), edge( s.chart, 3, !includeDirected );
	const bool first = trim.pair.earlier( edge.pair );
	require( first == ( offset > 0.f ) && !s.claim( trim ), "Trim acquired directed ownership" );
	if ( includeDirected && !first )
		require( s.direct( edge ), "Missing earlier contact" );
	require( s.arrive( trim ), "Independent trim contact lost" );
	if ( includeDirected && first )
		require( s.direct( edge ), "Missing later contact" );
	const auto& events = s.exchange.returns();
	require( events.size() == ( includeDirected ? 2u : 1u ), "Distinct contact merged by proximity" );
	s.shared( includeDirected && !first ? 1 : 0, false );
	if ( includeDirected ) {
		const auto& e = events.begin()[first ? 1 : 0];
		require( events.begin()[0].hit.serial < events.begin()[1].hit.serial &&
					 events.begin()[0].hit.contact.fraction < events.begin()[1].hit.contact.fraction &&
					 e.reply().stroke() == s.r.action.stroke && !e.hit.share.active(),
				 "Independent chronology or credit lost" );
	}
}
void passive( bool unavailable ) {
	ScenePair s( 0.f, unavailable, !unavailable );
	const Entry edge( s.chart, 3 );
	require( !s.claim( edge ) && s.arrive( edge ) && s.exchange.returns().size() == 1,
			 "Passive contact erased or promoted" );
	s.shared( 0, false );
}
void reservedFirst() {
	ScenePair s;
	const Entry edge( s.chart, 3 );
	require( s.claim( edge ) && !s.direct( edge ) && !s.exchange.returns().size(),
			 "Standalone delivery bypassed reservation" );
	require( s.arrive( edge ) && s.exchange.returns().size() == 1, "Reservation failed to publish one pair" );
	s.shared( 0, true );
}
void indexedAuthority() {
	// These candidates have genuine crossings. The direct API must
	// enforce the same ownership and chart rules as paired contact.
	for ( int mode = 0; mode < 5; ++mode ) {
		ScenePair s( mode == 0 ? .5f : 0.f, true, mode != 1 );
		const Entry entry( s.chart, mode == 0 ? 0 : 3 );
		if ( mode == 2 )
			s.begin(); // Missing prior observation.
		if ( mode == 3 )
			s.r.action.move = combat::Command::BackCut;
		if ( mode == 4 )
			++s.r.action.stroke;
		require( !s.direct( entry ) && !s.exchange.returns().size() && !s.exchange.delivered().count,
				 "Indexed bypass of span, usability, history or command ownership" );
	}
}
void replacedWithinDirect( uint32_t id, bool duringBind ) {
	ScenePair s;
	const Entry edge( s.chart, 3 );
	bool bound = false;
	const auto* event = s.exchange.direct(
		s.r, actor,
		[&]( auto& scan ) {
			scan.indexed( edge.pair, edge.track, edge.material );
			if ( !duringBind )
				s.replace( id );
		},
		[&]( unsigned ) {
			bound = true;
			if ( duringBind )
				s.replace( id );
			return Exchange::Surface{ edge.site, applause::anatomy( edge.site.part ),
									  matrix_identity_float3x3 };
		} );
	require( !event && bound == duringBind && !s.exchange.returns().size() && !s.exchange.delivered().count,
			 "Callback replacement inherited a confirmed result" );
	s.begin();
	require( !s.direct( edge ), "Replacement inherited directed motion" );
	s.begin();
	require( s.direct( edge ) && s.exchange.returns().size() == 1, "Rejected callback spent a fresh command" );
}
void generations() {
	for ( auto id : { actor, nell } ) {
		ScenePair s;
		const Entry edge( s.chart, 3 );
		s.replace( id );
		s.begin();
		require( !s.exchange.ready() && !s.claim( edge ) && !s.arrive( edge ) && !s.direct( edge ),
				 "First interval joined different owner poses" );
		s.begin();
		require( s.exchange.ready() && s.claim( edge ) && s.arrive( edge ), "Cannot rearm after replacement" );
		s.shared( 0, true );
	}
	for ( int mode = 0; mode < 2; ++mode ) {
		ScenePair s;
		const Entry edge( s.chart, 3 );
		if ( mode )
			s.r.action.guard = 2;
		else
			s.r.parryTarget = actor;
		require( !s.claim( edge ) && !s.direct( edge ), "Simultaneous offensive and defensive authority" );
	}
}
void stale( uint32_t id ) {
	ScenePair s;
	const Entry edge( s.chart, 3 );
	require( s.claim( edge ), "Missing candidate before replacement" );
	s.replace( id );
	// Intentionally call palm() after replacement. Re-stamping a fresh
	// handle must not revive the previously gathered material crossing.
	require( !s.arrive( edge ) && !s.direct( edge ) && !s.exchange.delivered().count &&
				 !s.exchange.returns().size(),
			 "Old-generation witness reached new owner" );
	s.begin();
	require( !s.claim( edge ), "Rebound owner inherited motion history" );
}
} // namespace
int main() {
	generations();
	same();
	same( nell );
	same( actor );
	separate( .5f, false );
	separate( .5f, true );
	separate( -.5f, true );
	passive( false );
	passive( true );
	reservedFirst();
	indexedAuthority();
	for ( auto id : { nell, actor } ) {
		replacedWithinDirect( id, false );
		replacedWithinDirect( id, true );
	}
	stale( nell );
	stale( actor );
}
