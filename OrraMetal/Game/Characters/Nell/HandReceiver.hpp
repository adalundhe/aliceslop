#pragma once
#include "Game/Enemies/Cast.hpp"
#include "Game/Combat/Exchange.hpp"
#include "Game/Combat/DirectedSurface.hpp"

namespace orra::impact {
// Keep only two poses of the same active stroke. Opposing sites and
// carried geometry are separate authored surfaces in one world frame.
class HandReceiver {
	using Frame = DirectedPose;
	std::shared_ptr<const DirectedSpan> span;
	static M4 held( const Receiver& r ) {
		auto m = r.gloves.pose.carried;
		for ( auto& column : m.columns )
			column.xyz = applause::local( column.xyz, -r.gloves.facing );
		return m;
	}
	Frame history[2]{};
	uint32_t actor = 0, stroke = 0;
	unsigned depth = 0;

	static Frame pose( V3 position, float yaw, const applause::Aim& aim, const BodyLoad& load, float phase,
					   bool second, const Receiver& r, V3 root ) {
		Frame now{ {}, applause::articulate( aim ), load };
		now.palmRoot = position;
		now.heldRoot = root;
		now.carried = held( r );
		for ( int n = 0; n < 2; ++n ) {
			auto m = applause::flight( n, phase, second, aim );
			for ( auto& v : m.columns )
				v.xyz = applause::local( v.xyz, -yaw );
			now.world[n] = m;
		}
		return now;
	}
	void remember( const Frame& now ) {
		if ( depth )
			history[1] = history[0];
		history[0] = now;
		depth = std::min( 2u, depth + 1 );
	}
	struct Candidate {
		DirectedWitness face;
		V3 pivot{};
	};
	Candidate gather( Exchange& x, const Receiver& r, uint32_t id, const Frame& now,
					  const applause::ContactSkin& skin, combat::SurfaceSweep& sweep ) {
		if ( !r.gloves.surface || !r.gloves.surface->activeSpan )
			throw std::logic_error( "Missing directed contact surface" );
		if ( !x.sampleHistory() || actor != id || stroke != r.action.stroke ||
			 span != r.gloves.surface->activeSpan )
			reset();
		actor = id;
		stroke = r.action.stroke;
		span = r.gloves.surface->activeSpan;
		if ( !depth || !r.action.active() || !r.gloves.body.usable( anatomy::Carried ) )
			return {};
		const auto& prior = history[0];
		const auto f = directedSurface( sweep, *span, skin, prior, now, depth >= 2 ? &history[1] : nullptr,
										x.injuries( actor ).detached() );
		if ( !f.arrived() )
			return {};
		const auto centre = applause::palm( f.side );
		return { f, applause::lerp( prior.project( f.side, centre, now.palmRoot ),
									now.project( f.side, centre, now.palmRoot ), f.pair.hit.fraction ) };
	}
	void publish( Exchange& x, const Receiver& r, const Candidate& pending, applause::PalmarDrive* drive ) {
		const auto& face = pending.face;
		const auto* event = x.direct(
			r, actor,
			[&]( auto& scan ) {
				if ( face.arrived() )
					scan.indexed( face.pair, face.track, face.material );
			},
			[&]( unsigned key ) {
				if ( !face.arrived() || face.pair.sourceCorner != key )
					throw std::logic_error( "Changed directed face" );
				return Exchange::Surface{ face.site, applause::anatomy( face.site.part ), face.worldToBind };
			} );
		if ( event && drive ) {
			const auto& h = event->hit;
			if ( h.recipient != actor || h.site.part >= 14 || h.site.part / 7 != face.side ||
				 h.stroke != stroke )
				throw std::logic_error( "Unbound directed palm transfer" );
			// A distinct fitted crossing never merges by distance.
			drive->support[face.side].receive( { h.serial, h.contact.fraction, h.site.part, false,
												 event->response.transfer.impulseNs, face.contactFromPalmRoot,
												 pending.pivot, h.site.bindCm },
											   2.f * applause::ContactSkin::cushion );
		}
	}

	template <class Resolve> struct Ordered {
		HandReceiver& hands;
		Exchange& exchange;
		const Receiver& recipient;
		const applause::ContactSkin& skin;
		V3 centre, root;
		float phase, dt;
		Resolve accept;
		applause::Pursuit* active = nullptr;
		Candidate candidate{};
		Frame poseAt( const applause::Pursuit& p ) const {
			return pose( centre, p.yaw, p.aim, p.drive.deformation(), phase, p.second, recipient, root );
		}
		void gather( applause::Pursuit& p ) {
			if ( !( dt > 0 ) || !recipient.gloves.surface || !exchange.sampling() )
				return;
			if ( !( p.last > 0.f ) )
				hands.reset();
			active = &p;
			candidate = hands.gather( exchange, recipient, p.instance, poseAt( p ), skin, p.sweep );
		}
		applause::PalmReceipt operator()( int n, const applause::Touch& tap, bool offered ) {
			const auto& f = candidate.face;
			if ( !active || !f.arrived() || !exchange.sampling() )
				return accept( n, tap, offered );
			// On the common interval both paths choose the first entry
			// of the same original faces. Reuse one root exactly. An
			// earlier crossing outside the incoming window stays separate.
			const auto& pair = tap.pair;
			const bool lead = applause::leading( n, active->second );
			const float span = phase - active->last;
			const auto u = f.pair.hit.fraction;
			const bool common = f.side == n && pair.arrived() && pair.sourceCorner == f.pair.sourceCorner &&
								pair.targetCorner == f.pair.targetCorner && span > 0.f &&
								u >= ( applause::commit( lead ) - active->last ) / span &&
								u <= ( applause::accent( lead ) + .014f - active->last ) / span;
			if ( common )
				exchange.paired( recipient, active->instance, pair, n );
			else if ( u < tap.time )
				hands.publish( exchange, recipient, candidate, &active->drive );
			return accept( n, tap, offered );
		}
		void complete( applause::Pursuit& p ) {
			if ( !active )
				return;
			if ( exchange.sampling() )
				hands.publish( exchange, recipient, candidate, &p.drive );
			// History must begin the next sweep at the displayed endpoint.
			hands.remember( poseAt( p ) );
		}
	};

public:
	template <class Resolve>
	auto ordered( Exchange& x, const Receiver& r, const applause::ContactSkin& skin, V3 centre, V3 root,
				  float t, float dt, Resolve accept ) {
		return Ordered<Resolve>{ *this, x, r, skin, centre, root, t, dt, accept };
	}
	void reset() { depth = 0; }
	void settle( const Receiver& current ) {
		if ( depth && span && current.gloves.surface && current.gloves.surface->activeSpan == span )
			history[0].carried = held( current );
	}
	uint64_t digest() const {
		if ( !depth )
			return 0;
		uint64_t h = uint64_t( actor ) << 32 | stroke;
		auto add = [&]( uint32_t v ) { h = ( h ^ v ) * 1099511628211ull; };
		auto vec = [&]( V4 v ) {
			for ( float x : { v.x, v.y, v.z, v.w } )
				add( std::bit_cast<uint32_t>( x ) );
		};
		for ( unsigned k = 0; k < depth; ++k ) {
			const auto& f = history[k];
			vec( simd_make_float4( f.palmRoot, 0.f ) );
			if ( span ) {
				vec( simd_make_float4( f.heldRoot, 0.f ) );
				for ( const auto& v : f.carried.columns )
					vec( v );
			}
			for ( const auto& m : f.world )
				for ( const auto& v : m.columns )
					vec( v );
			for ( const auto& p : f.fingers.pad )
				for ( auto v : { p.centre, p.front, p.side, p.up } )
					vec( v );
			for ( const auto& l : f.fingers.link )
				for ( auto v : { l.rotation, l.shift, l.pivot } )
					vec( v );
			for ( auto v : f.fingers.sheet )
				vec( v );
			add( f.fingers.detached );
			add( f.fingers.disabled );
			for ( auto v : { f.load.pressure, f.load.strain, f.load.impairment, f.load.loss } )
				vec( v );
		}
		return h;
	}
	void advance( Exchange& exchange, const Receiver& recipient, const Actor& target, float phase, bool second,
				  const applause::ContactSkin& skin, applause::PalmarDrive* drive = nullptr,
				  combat::SurfaceSweep* sweep = nullptr, V3 root = {} ) {
		if ( !exchange.sampling() ) {
			reset();
			return;
		}
		if ( recipient.gloves.surface ) {
			if ( !sweep )
				throw std::logic_error( "Directed receiver missing fitted sweep" );
			const auto now =
				pose( target.pos, target.yaw, target.aim, target.load, phase, second, recipient, root );
			const auto pending = gather( exchange, recipient, target.instance, now, skin, *sweep );
			publish( exchange, recipient, pending, drive );
			remember( now );
			return;
		}
		if ( span || recipient.gloves.posed )
			throw std::logic_error( "Directed receiver lost its posed surface" );
		if ( !exchange.sampleHistory() || actor != target.instance || stroke != recipient.action.stroke )
			reset();
		actor = target.instance;
		stroke = recipient.action.stroke;
		const auto now =
			pose( target.pos, target.yaw, target.aim, target.load, phase, second, recipient, root );
		const auto& prior = history[0];
		const auto& earlier = history[1];
		const auto& wounds = exchange.injuries( actor );
		const auto* event = exchange.direct(
			recipient, actor,
			[&]( auto& scan ) {
				if ( !depth || !scan.armed() || !recipient.gloves.body.usable( anatomy::Carried ) )
					return;
				// Mathematical tests with no loaded skin keep the span
				// query. A complete receiver never falls through to it.
				for ( int n = 0; n < 2; ++n ) {
					const V3 centre = applause::palm( n );
					if ( !scan.near( prior.project( n, centre ), now.project( n, centre ), 190.f ) )
						continue;
					const auto& field = skin.samples[n];
					if ( field.empty() )
						throw std::logic_error( "Missing directed hand material" );
					for ( unsigned i = 0; i < field.size(); ++i ) {
						const auto& v = field[i];
						const V3 p = prior.at( n, v ), q = now.at( n, v );
						constexpr auto r = applause::ContactSkin::cushion;
						if ( !scan.near( p, q, r ) || wounds.part( applause::part( v ) ).detached )
							continue;
						Trace motion{ p, q, {}, depth >= 2 };
						if ( motion.continuous )
							motion.earlier = earlier.at( n, v );
						scan.trace( ( i << 1 ) | unsigned( n ), motion, r );
					}
				}
			},
			[&]( unsigned key ) {
				const int n = key & 1;
				const auto& v = skin.samples[n].at( key >> 1 );
				const Location site{ v.p.xyz, v.n.xyz, applause::part( v ) };
				auto map = inverseChart( site.bindCm, [&]( V3 p ) {
					auto copy = v;
					copy.p.xyz = p;
					return now.at( n, copy );
				} );
				return Exchange::Surface{ site, applause::anatomy( site.part ), map };
			} );
		if ( drive && event ) {
			const auto& h = event->hit;
			const auto& c = h.contact;
			if ( h.recipient != target.instance || h.site.part >= 14 || h.stroke != stroke || !depth )
				throw std::logic_error( "Unbound directed palm transfer" );
			const int n = h.site.part / 7;
			const V3 centre = applause::palm( n );
			const V3 pivot = applause::lerp( prior.project( n, centre, target.pos ),
											 now.project( n, centre, target.pos ), c.fraction );
			drive->support[n].receive( { h.serial, c.fraction, h.site.part, true,
										 event->response.transfer.impulseNs, c.pointCm - target.pos, pivot,
										 h.site.bindCm },
									   2.f * applause::ContactSkin::cushion );
		}
		remember( now );
	}
};
} // namespace orra::impact
