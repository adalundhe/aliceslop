#pragma once
#include "Game/Enemies/Cast.hpp"
#include "Game/Combat/Exchange.hpp"
#include "Game/Enemies/GalleryLoad.hpp"
#include "Game/Enemies/GallerySurface.hpp"

namespace orra::fall {
inline impact::Shape source( unsigned slot ) {
	using enum impact::Object;
	using impact::Action;
	switch ( slot ) {
		case GalleryLittle:
			return { Knuckle, Action::Sweep, 3.3f, { 3.4f, 2.1f } };
		case GalleryRing:
			return { Knuckle, Action::Sweep, 4.1f, { 3.6f, 2.4f } };
		case GalleryMiddle:
			return { Knuckle, Action::Sweep, 4.8f, { 4.4f, 2.5f } };
		case GalleryIndex:
			return { Knuckle, Action::Sweep, 4.3f, { 4.2f, 2.4f } };
		case GalleryThumb:
			return { Knuckle, Action::Strike, 5.7f, { 5.1f, 2.7f } };
		case GalleryPalm:
			return { Palm, Action::Pin, 18.2f, { 15.6f, 12.1f } };
		case GalleryWrist:
			return { Palm, Action::Strike, 14.4f, { 11.6f, 7.8f } };
		case GalleryBracelet:
			return { Steel, Action::Sweep, 8.7f, { 9.f, 2.4f } };
		case GalleryForearm:
			return { Palm, Action::Sweep, 16.8f, { 17.4f, 10.1f } };
		default:
			throw std::invalid_argument( "Unknown Balcony contact source" );
	}
}

class Catch {
	struct Pin {
		unsigned index;
		GallerySite part;
		V3 place, normal;
		float radius;
	};
	// Measured vertices of the drawn OSS1 at the fingertip, pad, web,
	// wrist, narrow silver circlet and lower forearm. Never span a finger gap.
	static constexpr Pin pins[] = {
		{ 20768, GalleryLittle, { -7.34f, -32.06f, 194.86f }, { 0.10f, -0.02f, -0.99f }, 1.01f },
		{ 18830, GalleryLittle, { -6.61f, -31.28f, 199.35f }, { 0.64f, 0.77f, -0.06f }, 1.01f },
		{ 18893, GalleryLittle, { -6.16f, -31.01f, 203.46f }, { 0.45f, 0.88f, -0.12f }, 1.14f },
		{ 20758, GalleryRing, { 0.26f, -32.65f, 192.56f }, { -0.14f, -0.01f, -0.99f }, 1.08f },
		{ 18681, GalleryRing, { -0.98f, -32.32f, 196.50f }, { -0.61f, 0.79f, 0.02f }, 1.18f },
		{ 18735, GalleryRing, { -1.43f, -32.80f, 200.83f }, { -0.17f, 0.98f, -0.04f }, 1.24f },
		{ 20750, GalleryMiddle, { 5.63f, -34.24f, 192.98f }, { -0.17f, 0.09f, -0.98f }, 1.08f },
		{ 18940, GalleryMiddle, { 4.52f, -33.36f, 197.23f }, { -0.29f, 0.96f, -0.02f }, 1.24f },
		{ 21510, GalleryMiddle, { 3.57f, -33.63f, 201.15f }, { -0.27f, 0.95f, -0.15f }, 1.32f },
		{ 20782, GalleryIndex, { 11.19f, -33.27f, 197.82f }, { -0.03f, 0.02f, -1.00f }, 1.07f },
		{ 19122, GalleryIndex, { 9.14f, -32.57f, 202.00f }, { -0.65f, 0.72f, -0.24f }, 1.17f },
		{ 19034, GalleryIndex, { 7.87f, -32.70f, 205.65f }, { -0.20f, 0.97f, -0.10f }, 1.26f },
		{ 20788, GalleryThumb, { 14.70f, -31.00f, 212.13f }, { 0.00f, 1.00f, -0.00f }, 1.11f },
		{ 19812, GalleryThumb, { 13.45f, -31.00f, 212.15f }, { -0.00f, 1.00f, -0.00f }, 1.15f },
		{ 19764, GalleryThumb, { 11.72f, -31.00f, 215.80f }, { -0.00f, 1.00f, 0.00f }, 1.18f },
		{ 20596, GalleryPalm, { -6.30f, -31.00f, 207.91f }, { -0.00f, 1.00f, -0.00f }, 1.82f },
		{ 20719, GalleryPalm, { -1.75f, -31.07f, 207.90f }, { 0.20f, 0.96f, -0.19f }, 2.09f },
		{ 21281, GalleryPalm, { 2.14f, -32.01f, 208.11f }, { 0.18f, 0.94f, -0.29f }, 2.17f },
		{ 21465, GalleryPalm, { 6.32f, -32.59f, 208.37f }, { 0.07f, 0.95f, -0.29f }, 2.39f },
		{ 20007, GalleryPalm, { -5.85f, -31.02f, 213.32f }, { 0.02f, 1.00f, 0.01f }, 2.44f },
		{ 21405, GalleryPalm, { -0.61f, -31.20f, 212.99f }, { 0.02f, 0.99f, 0.12f }, 2.63f },
		{ 20234, GalleryPalm, { 5.14f, -31.55f, 212.92f }, { 0.39f, 0.90f, -0.21f }, 2.71f },
		{ 20683, GalleryPalm, { -3.61f, -31.39f, 218.41f }, { 0.21f, 0.98f, -0.02f }, 2.58f },
		{ 20304, GalleryPalm, { 3.17f, -31.42f, 218.00f }, { -0.23f, 0.97f, -0.00f }, 2.84f },
		{ 20712, GalleryPalm, { -3.92f, -31.19f, 222.77f }, { 0.05f, 1.00f, 0.07f }, 3.10f },
		{ 20116, GalleryPalm, { 4.57f, -31.19f, 223.09f }, { -0.03f, 0.99f, 0.12f }, 3.22f },
		{ 20988, GalleryWrist, { 2.27f, -41.94f, 229.05f }, { 0.88f, -0.38f, -0.28f }, 3.12f },
		{ 20569, GalleryWrist, { -6.84f, -37.12f, 227.02f }, { -0.80f, -0.49f, -0.34f }, 3.22f },
		{ 80745, GalleryBracelet, { 6.82f, -40.84f, 241.78f }, { 0.90f, -0.28f, -0.33f }, 2.51f },
		{ 80693, GalleryBracelet, { -7.14f, -39.62f, 241.92f }, { -0.93f, -0.18f, -0.33f }, 2.51f },
		{ 21007, GalleryForearm, { 4.63f, -42.74f, 253.69f }, { 0.84f, -0.53f, -0.10f }, 4.92f },
		{ 21676, GalleryForearm, { -5.15f, -38.34f, 262.08f }, { -0.99f, 0.15f, -0.08f }, 5.24f },
	};
	static_assert( std::size( pins ) <= impact::ProbePath::capacity );
	struct Mount {
		impact::Location site;
		V4 uv;
	};
	std::array<Mount, std::size( pins )> contacts{};
	bool bound = false;

public:
	// Verify membership in this specific draw, including nonzero base offsets.
	void bind( const Mesh& mesh, size_t base, size_t first, size_t count ) {
		bound = false;
		if ( first > mesh.indices.size() || count > mesh.indices.size() - first || count % 3 ||
			 base >= mesh.vertices.size() )
			throw std::runtime_error( "Incomplete Balcony draw" );
		std::vector<unsigned char> drawn( mesh.vertices.size() - base );
		for ( size_t i = 0; i < count; ++i ) {
			const auto index = mesh.indices[first + i];
			if ( index < base || index >= mesh.vertices.size() )
				throw std::runtime_error( "Invalid Balcony draw index" );
			drawn[index - base] = 1;
		}
		for ( unsigned i = 0; i < std::size( pins ); ++i ) {
			const auto& pin = pins[i];
			if ( pin.index >= drawn.size() || !drawn[pin.index] )
				throw std::runtime_error( "Undrawn Balcony contact site" );
			const auto& v = mesh.vertices[base + pin.index];
			const impact::Location here{ v.p.xyz, v.n.xyz, uint8_t( pin.part ) };
			if ( !here.valid() || !std::isfinite( simd_length_squared( v.uv ) ) || v.uv.x < 12.f ||
				 v.uv.x > 14.f || v.uv.y < 12.f || v.uv.y >= 700.f || v.uv.z < 0.f || v.uv.z > 1.f ||
				 v.p.w != ( pin.part == GalleryBracelet ? 33.f : 39.f ) ||
				 simd_distance( pin.place, here.bindCm ) > .014f ||
				 simd_distance( pin.normal, here.facing ) > .014f || v.uv.w != float( pin.part ) ||
				 site( v ) != pin.part )
				throw std::runtime_error( "Changed Balcony contact site " + std::to_string( pin.index ) );
			contacts[i] = { here, v.uv };
		}
		bound = true;
	}
	void visit( const Actor& actor, const auto& pose, const GalleryLoad& bearing, const auto& emit ) const {
		for ( unsigned i = 0; i < contacts.size(); ++i ) {
			const auto& link = contacts[i];
			const auto& mark = link.site;
			// Apply the same skin and current tendon excursion to the point
			// and its normal. The sphere ends at the indexed vertex.
			const V3 p = galleryPoint( mark.bindCm, link.uv, pose, bearing.locks(), false );
			const V3 n = galleryPoint( mark.facing, link.uv, pose, bearing.locks(), true );
			const float r = pins[i].radius;
			emit( i, actor.pos + world( p - r * n ), r, bearing.available( mark.part ) );
		}
	}
	void receive( impact::Exchange& exchange, const Receiver& recipient, const Actor& actor,
				  const GalleryLoad& bearing ) const {
		if ( !bound )
			throw std::logic_error( "Unbound directed counterpart" );
		const auto pose = galleryJoints( actor.load, actor.phase );
		exchange.direct(
			recipient, actor.instance,
			[&]( auto& scan ) {
				visit( actor, pose, bearing, [&]( unsigned i, V3 p, float radius, bool retained ) {
					scan.probe( i, p, radius, retained );
				} );
			},
			[&]( unsigned i ) {
				const auto& site = contacts[i].site;
				auto axis = [&]( V3 v ) {
					return world( galleryPoint( v, contacts[i].uv, pose, bearing.locks(), true ) );
				};
				const auto map = simd_transpose(
					simd_float3x3{ axis( V3{ 1, 0, 0 } ), axis( V3{ 0, 1, 0 } ), axis( V3{ 0, 0, 1 } ) } );
				return impact::Exchange::Surface{ site, anatomy( site.part ), map };
			} );
	}
	bool deliver( impact::Exchange& exchange, const Receiver& recipient, GalleryLoad& bearing, Actor& actor,
				  bool retreat ) const {
		if ( !bound )
			throw std::logic_error( "Missing Balcony contact surface" );
		if ( actor.action != 23 || !actor.instance )
			throw std::logic_error( "Invalid Balcony owner" );
		if ( !exchange.ready() || retreat || bearing.contacted() )
			return false;
		const float phase = actor.phase;
		const auto k = targets( phase );
		// Sample the approach before the fingers open. The first actual
		// advancing pair wins, including a sidestep back into the falling wrist.
		if ( !bearing.committed() )
			return false;
		const auto pose = galleryJoints( actor.load, phase );
		const bool armed = k.reach > 0.f && k.gather == 0.f && k.clearance.w > 0.f;
		exchange.start();
		visit( actor, pose, bearing, [&]( unsigned i, V3 p, float radius, bool retained ) {
			exchange.sample( i, p, radius, retained && armed );
		} );
		const auto q = exchange.finish();
		if ( !q.arrived() )
			return false;
		const auto& mark = contacts[q.probe].site;
		const bool turned = recipient.intercepts( actor.instance, q.station );
		const auto delivered = exchange.delivered().count, replies = exchange.returns().size();
		const auto axis = [&]( V3 v ) {
			return world( galleryPoint( v, contacts[q.probe].uv, pose, bearing.locks(), true ) );
		};
		const auto toBind = simd_transpose(
			simd_float3x3{ axis( V3{ 1, 0, 0 } ), axis( V3{ 0, 1, 0 } ), axis( V3{ 0, 0, 1 } ) } );
		exchange.commit( recipient, source( mark.part ), q, mark, anatomy( mark.part ), turned, &toBind );
		const bool hit = exchange.delivered().count > delivered;
		V3 recoil{};
		bool split = false;
		if ( exchange.returns().size() > replies ) {
			const auto& e = exchange.returns().begin()[replies];
			recoil = e.response.transfer.impulseNs;
			split = e.separated && mark.part == GalleryBracelet;
		} else if ( hit ) {
			const auto& h = exchange.delivered().lastContact();
			recoil = -impact::evaluate( h, orra::anatomy::tissue( h.site.part ) ).transfer.impulseNs;
		} else
			return false;
		bearing.receive( phase, recoil, world( q.track.now - q.track.before ) * ( 1.f - q.time ), hit, split );
		actor.load = bearing.load();
		return hit;
	}
};
} // namespace orra::fall
