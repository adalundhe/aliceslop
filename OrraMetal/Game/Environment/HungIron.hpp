#pragma once
#include "Game/City/City.hpp"
#include "Game/Environment/StormRelief.hpp"
#include "Game/Runtime/Visibility.hpp"
#include "Game/Physics/GatePose.hpp"
#include <utility>
#include <stdexcept>

namespace orra::environment {
// All physical stations use the shaft origin. The hinge source owns
// resistance, inertia and pressure. Rendering never advances the swing.
inline M4 hungPose( V3 shaft, V3 unitAxis, float angleRad ) {
	const auto rotation = simd_quaternion( angleRad, unitAxis );
	auto result = simd_matrix4x4( rotation );
	result.columns[3] = simd_make_float4( shaft, 1 );
	return result;
}
inline float travelAngle( const physics::drainage::GatePose& pose ) {
	if ( !pose.valid )
		return StormRelief::closedRad;
	const auto a = pose.angleRad;
	if ( !( std::isfinite( a ) && a >= StormRelief::openRad - .00001f &&
			a <= StormRelief::closedRad + .00001f ) )
		throw std::invalid_argument( "Pose outside mechanical stops" );
	return a;
}
struct LeafBounds {
	V3 low{}, high{};
	explicit LeafBounds( const Mesh& mesh ) {
		if ( mesh.vertices.empty() || mesh.indices.empty() || mesh.indices.size() % 3 )
			throw std::logic_error( "Empty outfall member" );
		low = high = mesh.vertices.front().p.xyz;
		for ( const auto& v : mesh.vertices ) {
			if ( !std::isfinite( simd_length_squared( v.p.xyz ) ) )
				throw std::logic_error( "Nonfinite fitting" );
			low = simd_min( low, v.p.xyz );
			high = simd_max( high, v.p.xyz );
		}
	}
	bool visible( const Visibility& frustum, M4 model ) const {
		V3 lo = model.columns[3].xyz, hi = lo;
		for ( int k = 0; k < 3; ++k ) {
			const auto a = model.columns[k].xyz * low[k], b = model.columns[k].xyz * high[k];
			lo += simd_min( a, b );
			hi += simd_max( a, b );
		}
		return frustum.intersects( lo, hi );
	}
};
// Upload only on a stream change. Exact angles and transforms are shared
// by both shadow passes and the colour pass. A missed draw deliberately
// severs the history chain, as does replacement at a different detail.
template <class Batch> class Sluices {
	struct Member {
		uint32_t portId;
		int x, y, lod;
		size_t slot;
		unsigned liquid;
		Batch batch;
		LeafBounds bounds;
		V3 anchor;
		Object object{};
		bool seen = false;
	};
	std::vector<Member> pages;

public:
	template <class Start, class Upload> void stream( const City& city, Start start, Upload upload ) {
		std::vector<Member> next;
		for ( const auto& p : city.parcels() ) {
			const auto* port = city.stormPort( p );
			if ( !port )
				continue;
			const auto& mesh = city.stormLeaf( p );
			const auto before = std::find_if( pages.begin(), pages.end(), [&]( auto& e ) {
				return e.slot == p.slot && e.x == p.x && e.y == p.y && e.lod == p.lod &&
					   e.portId == port->portId;
			} );
			const auto b = city.boundaries( p );
			if ( port->waterBoundary >= b.size() || b[port->waterBoundary].matter != City::Matter::Water )
				throw std::logic_error( "Invalid wet fixture route" );
			const auto local =
				unsigned( std::count_if( b.begin(), b.begin() + port->waterBoundary,
										 []( const auto& q ) { return q.matter == City::Matter::Water; } ) ) +
				1u;
			const auto index = unsigned( start( p ) ) + local;
			if ( before != pages.end() ) {
				next.push_back( std::move( *before ) );
				next.back().liquid = index;
			} else {
				next.push_back( Member{ port->portId, p.x, p.y, p.lod, p.slot, index, upload( mesh ),
										LeafBounds( mesh ), V3{ City::block * p.x, City::block * p.y, 0 } } );
			}
		}
		pages.swap( next );
	}
	template <class Query> void prepare( Query read, V3 origin, bool cut ) {
		for ( auto& e : pages ) {
			const auto pose = read( e.portId );
			const bool prior = e.seen && !cut;
			auto& o = e.object;
			o.prior = o.model;
			o.model =
				hungPose( ( e.anchor - origin ) + StormRelief::shaft, StormRelief::axis, travelAngle( pose ) );
			if ( !prior )
				o.prior = o.model;
			o.state = { 0, 0, prior ? 1.f : -1.f, float( e.liquid ) };
			o.absorbed.x = City::Reach::datumCm - origin.z;
			e.seen = false;
		}
	}
	template <class Draw> void submit( const Visibility& frustum, bool full, bool colour, Draw draw ) {
		for ( auto& e : pages ) {
			if ( !full && !e.bounds.visible( frustum, e.object.model ) )
				continue;
			draw( e.portId, std::as_const( e.object ), std::as_const( e.batch ) );
			if ( colour )
				e.seen = true;
		}
	}
	template <class Recorder> void trace( Recorder append ) const {
		for ( const auto& piece : pages )
			if ( piece.lod <= 1 )
				append( piece.portId, piece.object.model, piece.batch );
	}
	size_t count() const noexcept { return pages.size(); }
};
} // namespace orra::environment
