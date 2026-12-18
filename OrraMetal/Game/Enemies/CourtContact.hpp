#pragma once
#include "Game/Enemies/CourtRig.hpp"
#include "Game/Combat/SourceReceipt.hpp"
#include "Game/Enemies/Cast.hpp"

namespace orra::court {
inline constexpr float period = 3.15f, window = 1.07f;
inline V3 world( V3 p ) {
	return V3{ -p.x, -p.y, p.z };
}

inline impact::Shape contactShape( unsigned id ) {
	using enum impact::Object;
	using impact::Action;
	switch ( id ) {
		case CourtMask:
			return { Porcelain, Action::Strike, 32.4f, { 23.f, 15.f }, combat::Effect::Curse };
		case CourtTemple:
			return { Porcelain, Action::Strike, 20.7f, { 18.4f, 11.6f } };
		case CourtRunner:
			return { Steel, Action::Pin, 41.2f, { 21.6f, 8.4f } };
		case CourtThroat:
			return { Steel, Action::Strike, 29.7f, { 26.3f, 18.9f } };
		case CourtPlunger:
			return { Steel, Action::Pin, 28.9f, { 16.2f, 7.9f } };
		case CourtCoat:
		case CourtChest:
			return { Steel, Action::Pin, 54.8f, { 54.8f, 33.2f } };
		default:
			throw std::invalid_argument( "Unbound courtier bearing" );
	}
}

// Measured points on the indexed, evaluated casting. A pin sits one
// radius under the actual surface along the bind normal. The measured
// vertex is also the anchor for any damage returned at this contact.
class Landing {
	struct Pin {
		unsigned vertex;
		CourtSite slot;
		V3 bindCm;
		float radiusCm;
	};
	// IDs in the original OSS1. The check against independent coordinates
	// catches reordered exports, alternate masks and wrong mesh offsets.
	static constexpr Pin layout[] = { { 93667, CourtThroat, { 9, 13.5f, 344.2f }, 12 },
									  { 41647, CourtMask, { -7.9f, 19.7f, 353.2f }, 9 },
									  { 30247, CourtMask, { -17.7f, 18.2f, 370.1f }, 9 },
									  { 26119, CourtRunner, { 24.4f, 7.7f, 354 }, 8 },
									  { 26307, CourtRunner, { 14.4f, 17.1f, 362.2f }, 9 },
									  { 27940, CourtMask, { .8f, 22.1f, 366.6f }, 9 },
									  { 53987, CourtMask, { -9.4f, 29.2f, 376.9f }, 9 },
									  { 71004, CourtMask, { 34.5f, -.1f, 365.1f }, 6 },
									  { 28132, CourtMask, { 26.1f, 11.1f, 371.1f }, 8 },
									  { 28369, CourtRunner, { 14.9f, 20.9f, 377.8f }, 8 },
									  { 51464, CourtTemple, { -.6f, 25.4f, 385 }, 8 },
									  { 51877, CourtTemple, { -10.8f, 30.7f, 389.4f }, 8 },
									  { 35744, CourtMask, { 38.5f, 1.8f, 376.8f }, 6 },
									  { 34007, CourtMask, { 26.9f, 7.1f, 385.2f }, 7 },
									  { 33733, CourtTemple, { 19.6f, 20.2f, 389.4f }, 8 },
									  { 31405, CourtTemple, { 5.6f, 25.4f, 395.9f }, 8 },
									  { 33478, CourtTemple, { -6.9f, 27.1f, 401.9f }, 8 },
									  { 12934, CourtMask, { 31, -2.9f, 396 }, 8 },
									  { 40413, CourtMask, { 29.2f, 9.7f, 398.3f }, 8 },
									  { 33500, CourtTemple, { 20, 19.1f, 403.4f }, 8 },
									  { 42810, CourtTemple, { 7, 23.8f, 408.7f }, 8 },
									  { 37425, CourtMask, { 28, 5.7f, 409.4f }, 8 },
									  { 40359, CourtTemple, { 18.8f, 11.6f, 417 }, 9 },
									  { 34878, CourtTemple, { 9.5f, 18.8f, 416.5f }, 9 },
									  { 96202, CourtPlunger, { 60.4f, -.3f, 293.6f }, 12 },
									  { 95125, CourtChest, { 24.1f, 10.7f, 302.7f }, 14 },
									  { 86463, CourtCoat, { 44.7f, -20.2f, 304.2f }, 15 },
									  { 96009, CourtChest, { 52.3f, 4.5f, 245 }, 16 },
									  { 86224, CourtCoat, { 57.4f, -38.8f, 259.8f }, 20 },
									  { 99903, CourtChest, { 52.1f, 44.4f, 252.5f }, 20 },
									  { 95782, CourtChest, { 58.4f, -7, 200.4f }, 17 },
									  { 95757, CourtChest, { 60.6f, 16, 200.4f }, 17 } };
	static_assert( std::size( layout ) <= impact::ProbePath::capacity );
	struct Socket {
		impact::Location site;
		V4 uv;
	};
	std::array<Socket, std::size( layout )> links{};
	bool ready = false;

public:
	// appendCourt has already validated every index and rejected any
	// vertex without a triangle. Never bind to a different actor's range.
	void bind( const Mesh& mesh, size_t base ) {
		ready = false;
		for ( unsigned i = 0; i < std::size( layout ); ++i ) {
			const auto& pin = layout[i];
			if ( base >= mesh.vertices.size() || pin.vertex >= mesh.vertices.size() - base )
				throw std::runtime_error( "Missing courtier impact surface" );
			const auto& v = mesh.vertices[base + pin.vertex];
			const impact::Location site{ v.p.xyz, v.n.xyz, uint8_t( part( v ) ) };
			if ( !site.valid() || site.part != pin.slot || simd_distance( site.bindCm, pin.bindCm ) > .1f )
				throw std::runtime_error( "Changed courtier landmark " + std::to_string( pin.vertex ) );
			links[i] = { site, v.uv };
		}
		ready = true;
	}

	void visit( const Actor& actor, const auto& pose, const auto& emit ) const {
		for ( unsigned i = 0; i < links.size(); ++i ) {
			const auto& pin = links[i];
			const float radius = layout[i].radiusCm;
			const auto at = pin.site.bindCm - radius * pin.site.facing;
			emit( i, actor.pos + world( courtPoint( at, pin.uv, pose, false ) ), radius, true );
		}
	}
	void receive( impact::Exchange& exchange, const Receiver& recipient, const Actor& actor ) const {
		if ( !ready )
			throw std::logic_error( "Unbound directed counterpart" );
		const auto pose = courtJoints( actor.load, actor.phase );
		exchange.direct(
			recipient, actor.instance,
			[&]( auto& scan ) {
				visit( actor, pose, [&]( unsigned i, V3 p, float radius, bool retained ) {
					scan.probe( i, p, radius, retained );
				} );
			},
			[&]( unsigned i ) {
				const auto& site = links[i].site;
				const auto map = impact::inverseChart(
					site.bindCm, [&]( V3 p ) { return world( courtPoint( p, links[i].uv, pose, false ) ); } );
				return impact::Exchange::Surface{ site, anatomy( site.part ), map };
			} );
	}
	bool deliver( impact::Exchange& exchange, const Receiver& recipient, CourtDrive& drive, const Actor& actor,
				  bool retreat ) const {
		const float phase = actor.phase;
		if ( !exchange.ready() || retreat || !drive.available() || phase < .408f || phase > .658f )
			return false;
		if ( !ready )
			throw std::logic_error( "Missing courtier contact binding" );
		const bool armed = phase >= .457f && phase <= .65f;
		const auto pose = courtJoints( actor.load, phase );
		exchange.start();
		visit( actor, pose, [&]( unsigned i, V3 p, float radius, bool retained ) {
			exchange.sample( i, p, radius, retained && armed );
		} );
		const auto q = exchange.finish();
		if ( !q.arrived() )
			return false;
		const auto& site = links[q.probe].site;
		const auto shape = contactShape( site.part );
		const auto toBind = impact::inverseChart(
			site.bindCm, [&]( V3 p ) { return world( courtPoint( p, links[q.probe].uv, pose, false ) ); } );
		const auto result = impact::commitSource( exchange, recipient, actor.instance, shape, q, site,
												  anatomy( site.part ), toBind );
		if ( !result )
			return false;
		drive.receive( result.reaction().normalNs, std::clamp( site.bindCm.y / 35.f, -1.f, 1.f ) );
		return result.delivery != nullptr;
	}
};
} // namespace orra::court
