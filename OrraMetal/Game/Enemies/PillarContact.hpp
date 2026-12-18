#pragma once
#include "Game/Enemies/PillarFall.hpp"
#include "Game/Combat/SourceReceipt.hpp"

namespace orra::pillar {
inline simd_float3x3 worldToBind( FingerLink link ) {
	// The chart offset drops out for tangents. Invert the fixed street
	// heading, posed rotation and local plate compression, in that order.
	link.rotation.xyz = -link.rotation.xyz;
	const auto tangent = [&]( V3 v ) {
		V3 r = moveLink( world( v ), link, true );
		r.x /= 1.f - .10f * link.pivot.w;
		return r;
	};
	return { tangent( V3{ 1, 0, 0 } ), tangent( V3{ 0, 1, 0 } ), tangent( V3{ 0, 0, 1 } ) };
}
class Face {
	struct Pin {
		unsigned vertex;
		int link, kind;
		V3 bindCm;
		float radiusCm;
	};
	// EFF1's exposed high shell, projecting Gothic arch, upper sleeve,
	// open breast, helm, collar and sliding knee. These are indexed skin
	// landmarks. The spring, crush and movement of each feed the sweep.
	static constexpr Pin layout[] = {
		{ 40923, 5, 10, { 22.120f, -9.162f, 7.195f }, 11.0f },
		{ 40828, 5, 10, { 24.946f, 0.000f, 1.635f }, 10.0f },
		{ 40872, 5, 10, { 19.689f, -15.286f, 3.195f }, 10.0f },
		{ 41071, 5, 10, { 19.389f, -5.260f, 14.079f }, 10.0f },
		{ 40727, 5, 10, { 22.821f, -9.453f, -3.850f }, 9.0f },
		{ 40977, 5, 10, { 22.196f, 5.947f, 9.847f }, 9.0f },
		{ 40781, 5, 10, { 24.128f, 6.465f, -1.030f }, 9.0f },
		{ 41016, 5, 10, { 11.119f, -21.374f, 7.323f }, 8.0f },
		{ 41164, 5, 10, { 9.882f, -14.294f, 13.134f }, 10.0f },
		{ 41216, 5, 10, { 12.797f, -8.163f, 16.477f }, 9.0f },
		{ 40631, 5, 10, { 23.020f, -3.031f, -9.267f }, 8.0f },
		{ 40723, 5, 10, { 14.426f, -20.313f, -9.122f }, 6.0f },
		{ 50499, 29, 1, { 24.731f, 1.932f, -26.865f }, 3.0f },
		{ 50573, 29, 1, { 23.975f, 0.493f, -21.000f }, 4.0f },
		{ 50647, 29, 1, { 23.218f, -0.946f, -15.134f }, 5.0f },
		{ 50758, 29, 1, { 22.084f, -3.105f, -6.336f }, 5.0f },
		{ 46570, 29, 1, { 24.215f, 3.580f, 1.825f }, 5.0f },
		{ 46589, 29, 1, { 24.701f, 3.684f, 6.771f }, 5.0f },
		{ 46627, 29, 1, { 25.036f, 3.098f, 16.116f }, 5.0f },
		{ 46684, 29, 1, { 23.897f, 0.216f, 28.752f }, 5.0f },
		{ 56791, 7, 1, { 2.271f, 16.238f, -23.519f }, 8.0f },
		{ 56718, 7, 1, { -3.709f, 16.138f, -29.888f }, 8.0f },
		{ 54203, 7, 1, { -4.900f, 13.719f, -38.674f }, 7.0f },
		{ 54093, 7, 1, { -5.660f, 11.131f, -48.802f }, 6.0f },
		{ 4423, 1, 1, { 21.448f, -30.084f, 24.307f }, 7.0f },
		{ 4436, 1, 1, { 4.886f, -41.132f, 27.582f }, 8.0f },
		{ 29803, 3, 1, { 4.711f, 10.490f, -21.885f }, 7.0f },
		{ 30620, 3, 1, { 9.271f, 15.361f, -2.491f }, 8.0f },
		{ 18344, 4, 1, { 0.228f, -20.890f, -3.472f }, 6.0f },
		{ 18388, 4, 1, { -7.386f, -17.052f, 2.164f }, 5.0f },
		{ 73976, 25, 11, { 10.143f, 6.046f, -8.362f }, 7.0f },
		{ 74073, 25, 11, { 16.463f, 0.000f, 6.289f }, 6.0f },
	};
	static_assert( std::size( layout ) <= impact::ProbePath::capacity );
	struct SocketPin {
		impact::Location site;
		V4 uv;
	};
	std::array<SocketPin, std::size( layout )> pins{};
	Sole sole;
	bool bound = false;

public:
	const Sole& support() const { return sole; }
	void bind( const Mesh& mesh, uint32_t start, uint32_t count ) {
		bound = false;
		if ( !count || count % 3 || size_t( start ) + count > mesh.indices.size() )
			throw std::invalid_argument( "Missing Broken Pillar triangles" );
		const auto begin = mesh.indices.begin() + start, end = begin + count;
		const auto [low, high] = std::minmax_element( begin, end );
		if ( *high >= mesh.vertices.size() )
			throw std::runtime_error( "Invalid Broken Pillar vertex range" );
		std::vector<bool> used( *high - *low + 1 );
		for ( auto i = begin; i != end; ++i )
			used[*i - *low] = true;
		for ( unsigned i = 0; i < pins.size(); ++i ) {
			const auto& pin = layout[i];
			if ( pin.vertex >= used.size() || !used[pin.vertex] )
				throw std::runtime_error( "Missing Broken Pillar landmark" );
			const auto& v = mesh.vertices[*low + pin.vertex];
			const impact::Location site{ v.p.xyz, v.n.xyz, uint8_t( pillarSite( pin.link, pin.kind ) ) };
			if ( !site.valid() || v.uv.w != pin.link || v.uv.x != pin.kind ||
				 simd_distance( pin.bindCm, v.p.xyz ) > .02f )
				throw std::runtime_error( "Changed Broken Pillar landmark " + std::to_string( pin.vertex ) );
			pins[i] = { site, v.uv };
		}
		sole.bind( mesh, *low, used );
		bound = true;
	}

	void visit( const Actor& actor, const auto& pose, const impact::Injuries& wounds, const auto& emit ) const {
		for ( unsigned i = 0; i < pins.size(); ++i ) {
			const auto& pin = pins[i];
			const auto& site = pin.site;
			const V3 surface = pillarPoint( site.bindCm, pin.uv, pose, false );
			const V3 normal = pillarPoint( site.facing, pin.uv, pose, true );
			const auto radius = layout[i].radiusCm;
			const auto centre = surface - radius * normal;
			const bool armed = !wounds.part( site.part ).detached;
			emit( i, actor.pos + world( centre ), radius, armed );
		}
	}
	void receive( impact::Exchange& exchange, const Receiver& recipient, const Actor& actor,
				  const impact::Injuries& wounds ) const {
		if ( !bound )
			throw std::logic_error( "Unbound directed counterpart" );
		const auto pose = joints( actor.load, actor.phase );
		exchange.direct(
			recipient, actor.instance,
			[&]( auto& scan ) {
				visit( actor, pose, wounds, [&]( unsigned i, V3 p, float radius, bool retained ) {
					scan.probe( i, p, radius, retained );
				} );
			},
			[&]( unsigned i ) {
				auto site = pins[i].site;
				site.bindCm = pillarChart( site.bindCm, layout[i].link );
				return impact::Exchange::Surface{ site, profile( site.part ),
												  worldToBind( pose.link[layout[i].link] ) };
			} );
	}
	bool deliver( impact::Exchange& exchange, const Receiver& recipient, Drive& drive, Actor& actor,
				  Ruins& ruins, bool retreat ) const {
		const float phase = actor.phase;
		if ( !exchange.ready() || phase < .51f || phase > .66f || drive.struck() || retreat )
			return false;
		if ( !bound || !drive.live() )
			throw std::logic_error( "Missing Broken Pillar contact binding" );
		const auto pose = joints( actor.load, phase );
		const auto& wounds = exchange.injuries( actor.instance );
		exchange.start();
		visit( actor, pose, wounds, [&]( unsigned i, V3 p, float radius, bool retained ) {
			exchange.sample( i, p, radius, retained && phase >= .57f );
		} );
		const auto q = exchange.finish();
		if ( !q.arrived() )
			return false;
		auto site = pins[q.probe].site;
		site.bindCm = pillarChart( site.bindCm, layout[q.probe].link );
		const auto shape = contactShape( site.part, wounds.part( site.part ).disabled );
		const auto inverse = worldToBind( pose.link[layout[q.probe].link] );
		const auto result = impact::commitSource( exchange, recipient, actor.instance, shape, q, site,
												  profile( site.part ), inverse );
		if ( !result )
			return false;
		if ( result.reciprocal )
			ruins.releaseArch( *result.reciprocal, drive, actor );
		actor.load = drive.receive( phase, result.reaction().normalNs, result.turned(), site.part );
		return result.delivery != nullptr;
	}
};
} // namespace orra::pillar
