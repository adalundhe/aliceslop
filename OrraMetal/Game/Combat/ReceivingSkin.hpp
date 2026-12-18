#pragma once
#include "Game/Characters/Nell/EyeStudy.hpp"
#include "Game/Characters/Nell/Furrow.h"
#include "Game/Characters/Nell/HandSkin.h"
#include "Game/Combat/GloveBounds.hpp"
#include "Game/Characters/Nell/LidContact.h"
#include "Game/Combat/SurfaceIndex.hpp"
#include "Game/Combat/DirectedSpan.hpp"
#include "Game/Characters/Nell/NellParts.hpp"
#include <limits>
#include <memory>
#include <utility>
#include <vector>

namespace orra {
struct Nell;
namespace combat {
// One completed local pose. Apply root travel and heading separately at
// each end of the interval before interpolating the two posed vertices.
struct ReceivingPose {
	M4 forearm[2]{}, carried{};
	HandPose hands{};
	M4 head{}, thorax{}, neck{}, root{}, bend{};
	V4 spin[7]{}, dual[7]{};
	FacePose face{};
	LidSupport lids{};
	float key = 0, influence = 0;
	static ReceivingPose capture( const M4* bones, const HandPose& hands, const FacePose& face,
								  const LidFrame& eyes, unsigned sample, float yoke, const CollarPose& collar );
};

// Loaded once, before retiring the draw mesh. All vertex lookups below
// are in dense space. Each face retains the submitted winding and the
// first corner's offset in Nell's original index buffer.
struct ReceivingSkin {
	struct Face {
		uint32_t v[3], first;
		uint8_t site;
	};
	std::vector<Face> faces;
	SurfaceIndex index;
	std::shared_ptr<const impact::DirectedSpan> activeSpan;
	// Both arrays must be immutable, full-length copies of the prepared
	// take and controls. Retain their backing storage across mesh retirement.
	static std::shared_ptr<const ReceivingSkin> fit( const Nell& nell, std::shared_ptr<const Delta> take,
													 std::shared_ptr<const FaceDelta> controls );
	static std::shared_ptr<const ReceivingSkin> fit( const std::shared_ptr<const Nell>& owner );
	size_t size() const { return points.size(); }
	V3 bind( uint32_t id ) const { return points.at( id ).bind(); }
#include "Game/Combat/ReceiverBounds.inl"
	uint32_t source( uint32_t id ) const { return points.at( id ).source; }
	uint8_t site( uint32_t id ) const { return points.at( id ).site; }
	uint8_t material( uint32_t id ) const { return points.at( id ).material; }
	// Only unblended hand sites with no active field or knuckle gather
	// move exactly with a single link. All other sites must use at().
	int fixedHandLink( uint32_t id ) const {
		if ( id < firstGlove )
			return -1;
		const auto k = id - firstGlove;
		const auto& b = bindings.at( k );
		if ( b.count || ( k < gather.size() && gather[k] != UINT32_MAX ) )
			return -1;
		if ( b.weight == 0 || b.a == b.b )
			return b.a;
		return b.weight == 65535 ? b.b : -1;
	}
	using Box = std::pair<V3, V3>;
	// Ordinal in index.regions[anatomy::Head].tops. Facing centimetres,
	// before applying this endpoint's heading and root translation.
	Box headBounds( uint32_t ordinal, const ReceivingPose& pose ) const;

	V3 at( uint32_t id, const ReceivingPose& pose ) const {
		const auto& v = points.at( id );
		if ( id < portrait.size() ) {
			auto p = facialPoint( portrait[id], v.bind(), pose );
			if ( v.material != 13 || id - lipFirst >= lipIndex.size() )
				return p;
			const auto k = lipIndex[id - lipFirst];
			if ( k == UINT32_MAX )
				return p;
			const auto& g = furrows[k];
			auto current = [&]( unsigned j ) { return facialPoint( portrait[j], points[j].bind(), pose ); };
			return p + furrow::shift( g, current( g.across1 ) - current( g.across0 ),
									  current( g.along1 ) - current( g.along0 ) );
		}
		if ( id < firstGlove ) {
			const M4& bone = v.site == anatomy::Carried ? pose.carried : pose.forearm[v.site == anatomy::CuffR];
			return simd_mul( bone, simd_make_float4( v.bind(), 1.f ) ).xyz;
		}
		const auto& hand = pose.hands.side[v.site == anatomy::HandR];
		const auto k = id - firstGlove;
		if ( k >= gather.size() || gather[k] == UINT32_MAX )
			return raw( k, hand );
		const auto& g = folds[gather[k]];
		auto normal = g.normal;
		const auto p = glovePoint( hand, bindings[k], fields.data(), v.bind(), normal );
		// Metal gathers from the immutable pre-gather buffer. Evaluating
		// either neighbour with at() here would apply its fold twice.
		const auto& s = g.line;
		const auto shift =
			gloveGather( s, simd_distance( raw( s.lower, hand ), p ), simd_distance( raw( s.upper, hand ), p ) )
				.shift;
		return p + simd_normalize( normal ) * shift;
	}

private:
	struct Point {
		float x, y, z;
		uint32_t source;
		uint8_t site, material;
		V3 bind() const { return V3{ x, y, z }; }
	};
	struct Fold {
		KnuckleSite line;
		V3 normal;
	};
	struct Track {
		uint32_t row, range;
		uint16_t cervical;
		uint8_t material;
	};
	std::vector<Track> portrait;
	uint32_t lipFirst = 0;
	std::vector<uint32_t> lipIndex;
	std::vector<furrow::Gauge> furrows;
	std::vector<NeckSite> seam;
	struct HeadGroup {
		V3 low{}, high{};
		uint32_t firstGain{}, endGain{}, firstExact{}, endExact{};
		float globeRadius{};
		bool lid{}, insert{};
	};
	struct Gain {
		float x, y, z;
		uint32_t channel;
	};
	std::vector<HeadGroup> headGroups;
	std::vector<Gain> headGains;
	std::vector<uint32_t> headExact;
	void fitHeadBounds();
	static constexpr float rounding( unsigned operations ) {
		const float e = operations * std::numeric_limits<float>::epsilon();
		return e / ( 1.f - e );
	}
	std::shared_ptr<const Delta> samples;
	std::shared_ptr<const FaceDelta> controls;
	uint32_t stride = 0;
	uint32_t firstGlove = 0;
	std::vector<Point> points;
	std::vector<HandBind> bindings;
	std::vector<HandDelta> fields;
	std::vector<uint32_t> gather;
	std::vector<Fold> folds;
	V3 raw( uint32_t k, const HandBasis& hand ) const {
		V3 unused{};
		return glovePoint( hand, bindings[k], fields.data(), points[firstGlove + k].bind(), unused );
	}
	static V3 point( const M4& m, V3 p ) { return simd_mul( m, simd_make_float4( p, 1.f ) ).xyz; }
	static V3 blend( V3 a, V3 b, float t ) { return a + t * ( b - a ); }

	// Glass.deform carries the authored NC01 motion on three links and
	// blends those with the live skeleton before seating the collar.
	static V3 cervicalPoint( V3 p, V3 local, const NeckSite& site, const ReceivingPose& pose ) {
		V4 real{ 0, 0, 0, site.upper.w }, dual{};
		for ( int i = 0; i < 7; ++i ) {
			float w = i < 4 ? site.lower[i] : site.upper[i - 4];
			real += pose.spin[i] * w;
			dual += pose.dual[i] * w;
		}
		const float inv = 1.f / std::max( simd_dot( real, real ), 1.e-7f );
		local += site.restore.xyz;
		V3 r = real.xyz;
		const V3 turn = 2.f * simd_cross( r, simd_cross( r, local ) + real.w * local );
		const V3 shift = real.w * dual.xyz - dual.w * r + simd_cross( r, dual.xyz );
		const V3 quiet = local + ( turn + shift ) * inv, live = local - site.restore.xyz;
		auto link = [&]( const M4& a, const M4& b ) {
			return blend( point( a, live ), point( b, quiet ), pose.influence );
		};
		const V3 a = link( pose.thorax, pose.root ), b = link( pose.neck, pose.bend );
		const V3 c = link( pose.head, pose.head );
		const float join = lidEase( 142.12f, 147.3f, p.z );
		const float attach = std::max( float( site.upper.w ), lidEase( 145.5f, 150.85f, p.z ) );
		const V3 q = blend( blend( a, b, join ), c, attach );
		const float tuck = 1.f - lidEase( 140.55f, 143.43f, p.z );
		const V3 facing = pose.thorax.columns[2].xyz;
		const V4 inset{ -.072f * ( p.x + 1.75f ), -.071f * p.y, -.34f, 0.f };
		return q + tuck * ( simd_mul( pose.thorax, inset ).xyz -
							facing * std::max( simd_dot( q - a, facing ), 0.f ) );
	}
	V3 facialPoint( const Track& t, V3 p, const ReceivingPose& pose ) const {
		V3 delta{};
		if ( t.row != UINT32_MAX )
			delta =
				quietDelta( pose.key, [&]( int f ) { return samples.get()[size_t( f ) * stride + t.row]; } );
		V3 local = p + delta;
		const float z = local.z;
		if ( pose.face.gate.x > 0.f ) {
			V3 unused{};
			if ( t.material == 12 )
				local = turnGlobe( pose.face, local );
			else if ( t.range )
				local = flexSite( pose.face, t.range, controls.get(), p, delta, false, unused );
		}
		if ( t.material == 11 )
			local = supportLid( local, p, pose.lids );
		if ( t.cervical != UINT16_MAX )
			return cervicalPoint( p, local, seam[t.cervical], pose );
		if ( t.material == 5 ) {
			// Glass.bone samples the insert carrier before live flexion.
			V3 low =
				blend( point( pose.thorax, local ), point( pose.neck, local ), lidEase( 141.f, 146.5f, z ) );
			return blend( low, point( pose.head, local ), lidEase( 146.5f, 149.f, z ) );
		}
		return point( pose.head, local );
	}
};

inline ReceivingSkin::Box ReceivingSkin::headBounds( uint32_t ordinal, const ReceivingPose& pose ) const {
	const auto& group = headGroups.at( ordinal );
	const auto& f = pose.face;
	constexpr float inf = std::numeric_limits<float>::infinity();
	V3 low{ inf, inf, inf }, high = -low;
	auto include = [&]( V3 p ) {
		if ( !std::isfinite( simd_length_squared( p ) ) )
			throw std::invalid_argument( "Nonfinite head envelope" );
		low = simd_min( low, p );
		high = simd_max( high, p );
	};
	auto exact = [&]() -> Box {
		const auto top = index.regions[anatomy::Head].tops.at( ordinal );
		const auto& node = index.nodes[top];
		for ( uint32_t i = node.first; i < node.first + node.count; ++i )
			for ( auto v : faces[i].v )
				include( at( v, pose ) );
		return { low, high };
	};
	if ( !( pose.key >= 0.f && pose.key < 192.f ) )
		throw std::invalid_argument( "Invalid head take position" );
	// The NC01 seam has a pose-dependent dual quaternion denominator
	// and a collar correction. Evaluate its few actual vertices directly.
	for ( auto j = group.firstExact; j < group.endExact; ++j )
		include( at( headExact[j], pose ) );
	if ( group.low.x > group.high.x )
		return { low, high };

	V3 reach{};
	if ( f.gate.x > 0.f ) {
		// Masking a quiet delta can only move it towards zero on this
		// domain. Unconstrained custom expression inputs use the exact path.
		if ( !( f.gate.y >= 0 && f.gate.y <= 1 && f.gate.z >= 0 && f.gate.z <= 1 ) )
			return exact();
		for ( auto i = group.firstGain; i < group.endGain; ++i ) {
			const auto& g = headGains[i];
			const float gain = std::abs( facialWeight( f, g.channel ) * .0001f );
			reach += gain * V3{ g.x, g.y, g.z };
		}
		// turnGlobe is a nested cross product about either eye centre.
		// The norm bound holds even for a non-unit quaternion.
		if ( group.globeRadius > 0.f ) {
			float shift = 0.f;
			for ( const auto& q : f.globe ) {
				const float r = simd_length( q.xyz );
				if ( !std::isfinite( r + std::abs( q.w ) ) )
					throw std::invalid_argument( "Nonfinite globe orientation" );
				shift = std::max( shift, 2.f * r * ( r + std::abs( q.w ) ) * group.globeRadius );
			}
			reach += shift;
			reach.x += .045f;
		}
	}
	V3 a = group.low - reach, b = group.high + reach;
	if ( group.lid ) {
		// supportLid interpolates towards the rail. In orbitSlide every
		// factor other than the authored arc and advance lies in [0,1].
		a.x -= .90f * ( .128f + .352f );
		b.z += .90f * ( .772f + .007f );
		float minX = inf, maxX = -inf;
		for ( const auto& line : pose.lids.edge )
			for ( const auto& v : line ) {
				if ( !( v.w >= 0 && v.w <= 1 && std::isfinite( simd_dot( v, v ) ) ) )
					return exact();
				minX = std::min( minX, float( v.x ) );
				maxX = std::max( maxX, float( v.x ) );
			}
		// The rail offset is .046 + h(.521 - .363h) for 0 < h < 1.28.
		a.x = std::min( float( a.x ), minX + .046f );
		b.x = std::max( float( b.x ), maxX + .046f + .521f * .521f / ( 4.f * .363f ) );
	}
	// Bound absolute sums before cancellation. The reduction has at
	// most FaceChannels terms and flexSite applies at most 31 per vertex.
	const auto error =
		rounding( FaceChannels + 128 ) * ( 1.f + simd_max( simd_abs( a ), simd_abs( b ) ) + reach );
	a -= error;
	b += error;
	auto project = [&]( const M4& m ) {
		V3 l = m.columns[3].xyz, h = l, magnitude = simd_abs( l );
		for ( int k = 0; k < 3; ++k ) {
			const V3 x = m.columns[k].xyz * a[k], y = m.columns[k].xyz * b[k];
			l += simd_min( x, y );
			h += simd_max( x, y );
			magnitude += simd_max( simd_abs( x ), simd_abs( y ) );
		}
		const auto slack = rounding( 32 ) * ( 1.f + magnitude );
		include( l - slack );
		include( h + slack );
	};
	project( pose.head );
	// The pre-flex insert carrier is a convex combination of links.
	if ( group.insert ) {
		project( pose.neck );
		project( pose.thorax );
		const auto slack = rounding( 32 ) * ( 1.f + simd_max( simd_abs( low ), simd_abs( high ) ) );
		low -= slack;
		high += slack;
	}
	return { low, high };
}
} // namespace combat
} // namespace orra
