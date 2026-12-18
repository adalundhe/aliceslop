#pragma once
#include "Game/Combat/CombatAttachment.hpp"
#include "Game/Combat/Receiver.hpp"

namespace orra::impact {
// These are game action profiles. Contact position, normal, relative
// velocity and acceleration come exclusively from the posed pair.
inline Shape actionProfile( combat::Command move ) {
	using enum combat::Command;
	switch ( move ) {
		case Cut:
			return { Object::Sword, Action::Slice, 1.63f, { 4.1f, .62f } };
		case BackCut:
			return { Object::Sword, Action::Slice, 1.63f, { 3.8f, .62f } };
		case Sweep:
			return { Object::Sword, Action::Sweep, 1.63f, { 5.4f, .62f } };
		case Point:
		case Lunge:
			return { Object::Sword, Action::Pierce, 1.63f, { .97f, .61f } };
		default:
			throw std::logic_error( "Missing directed action profile" );
	}
}

// One fixed set of opposing features. History begins during preparation,
// including stationary targets. Never sweep across a cut or selection.
class DirectedPath {
public:
	static constexpr unsigned capacity = 32;
	void begin( const combat::Sample& s, bool ready ) {
		if ( !ready || !sampled || s.stroke != stroke || command != s.move )
			reset();
		sampled = false;
		stroke = s.stroke;
		command = s.move;
		contact = s.contact;
		cancel = !ready || !combat::directed( s.move ) || !s.stroke || s.stroke == spent;
		if ( cancel )
			reset();
	}
	void reset() { depth = count = 0; }
	bool waiting() const { return !cancel && !sampled; }
	bool continuous() const { return depth > 0; }
	bool matches( const combat::Sample& action ) const {
		return stroke == action.stroke && command == action.move && contact == action.contact;
	}
	bool authorizes( const Receiver& r, const combat::SurfacePair& pair ) const {
		const auto& field = r.gloves.surface;
		return waiting() && continuous() && matches( r.action ) && r.action.active() && !r.parryTarget &&
			   !r.action.guard && r.gloves.body.usable( anatomy::Carried ) && field && field->activeSpan &&
			   pair.hit.fraction >= 0.f && pair.hit.fraction <= 1.f && pair.site == anatomy::Carried &&
			   pair.sourceCorner != UINT32_MAX && pair.receiving < field->faces.size() &&
			   field->faces[pair.receiving].first == pair.targetCorner &&
			   field->faces[pair.receiving].site == pair.site &&
			   field->activeSpan->contains( pair.targetCorner );
	}
	void paid() {
		spent = stroke;
		cancel = true;
		reset();
	}
	uint64_t digest() const {
		uint64_t key = spent;
		if ( cancel )
			return key;
		auto add = [&]( uint32_t v ) { key = ( key ^ v ) * 1099511628211ull; };
		add( stroke );
		add( uint32_t( command ) | ( uint32_t( contact ) << 8u ) );
		add( depth );
		add( count );
		add( sampled );
		for ( unsigned i = 0; i < count; ++i )
			for ( auto p : { points[i].before, points[i].now } )
				for ( float x : { p.x, p.y, p.z } )
					add( std::bit_cast<uint32_t>( x ) );
		return key;
	}

	class Scan {
	public:
		Scan( DirectedPath& history, const Targets& bodies, const Receiver& r )
			: state( history ), targets( bodies ), receiver( r ), active( r.action.active() ) {
			using S = applause::Receipt;
			const auto& body = r.gloves.body;
			const auto end = body.start[S::Head];
			if ( end > body.start[S::Count] || end <= body.start[S::Edging] + combat::spans ||
				 body.parts.at( end - 1 ) != anatomy::Carried ||
				 body.parts.at( end - 1 - combat::spans ) != anatomy::Carried )
				throw std::logic_error( "Missing directed attachment stations" );
			last = end - 1;
			first = last - combat::spans;
			if ( targets.ready() )
				bounds = targets.spanBounds( first, last );
			else if ( state.continuous() )
				throw std::logic_error( "Discontinuous directed interval" );
		}
		void probe( unsigned i, V3 point, float radius, bool present = true ) {
			if ( i >= capacity || i != count || !( radius > 0 ) ||
				 !std::isfinite( simd_length_squared( point ) ) )
				throw std::logic_error( "Invalid directed sample" );
			auto& x = state.points[count++];
			if ( state.depth && i < state.count ) {
				x = { x.now, point, x.before, state.depth >= 2 };
				if ( present )
					trace( i, x, radius );
			} else
				x = { point, point };
		}
		// Dense deformations can supply the identical material point at
		// all three times, without a per-vertex history allocation.
		void trace( unsigned i, const Trace& path, float radius ) {
			if ( active && state.continuous() && near( path.before, path.now, radius ) )
				targets.gatherSpan( best, path, radius, i, first, last, combat::tipRadiusCm );
		}
		bool near( V3 a, V3 b, float radius ) const {
			const float pad = combat::tipRadiusCm + radius;
			return !bounds.misses( simd_min( a, b ) - pad, simd_max( a, b ) + pad );
		}
		// A fitted pair supplies an exact trajectory for the material
		// point. The chart's first station selects its rigid bind palette.
		void indexed( const combat::SurfacePair& pair, const Trace& track,
					  const combat::MaterialCrossing& material ) {
			if ( !active || !pair.arrived() || !material.valid() || material.site != anatomy::Carried ||
				 pair.targetCorner != material.targetCorner || best.arrived() )
				throw std::logic_error( "Invalid directed material pair" );
			if ( !state.authorizes( receiver, pair ) )
				return;
			best = { pair.hit.fraction, first, pair.sourceCorner, track };
			fitted = material;
		}
		const combat::MaterialCrossing* material() const { return fitted.valid() ? &fitted : nullptr; }
		bool armed() const { return active; }
		const Crossing& winner() const { return best; }
		void finish() {
			if ( state.depth && state.count != count )
				throw std::logic_error( "Changed directed topology" );
			state.sampled = true;
			state.count = count;
			state.depth = std::min( 2u, state.depth + 1 );
		}

	private:
		DirectedPath& state;
		const Targets& targets;
		const Receiver& receiver;
		bool active;
		unsigned first, last, count = 0;
		applause::CatchZone::Bounds bounds{};
		Crossing best;
		combat::MaterialCrossing fitted{};
	};

private:
	std::array<Trace, capacity> points{};
	uint32_t stroke = 0, spent = 0;
	combat::Command command{};
	bool contact = false;
	unsigned depth = 0, count = 0;
	bool sampled = false, cancel = true;
};
} // namespace orra::impact
