#pragma once
#include "Game/Enemies/ApplauseSkin.h"
#include "Game/Combat/SurfaceSweep.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace orra::applause {
// Compile only after the final face ordering. A range owns no pose and
// retains no pointers into the mesh. The caller still projects the actual
// indexed skin for every leaf that survives the broad phase.
class PalmBounds {
	using Box = combat::ContactWindow;
	struct Patch {
		uint32_t first, count;
	};
	struct Group {
		Box bind;
		int link;
		float low, high;
	};
	std::vector<Patch> patches;
	std::vector<Group> groups;

public:
	uint32_t append( const combat::StrikingSkin& skin, uint32_t first, uint32_t count ) {
		if ( !count || first >= skin.faces.size() || count > skin.faces.size() - first )
			throw std::invalid_argument( "Invalid palm patch" );
		// Unweighted bed, then a rigid set and two weight intervals per
		// link. Split each blend at its midpoint to limit arc expansion.
		constexpr size_t bins = 1 + 3 * 30;
		std::array<Group, bins> pending;
		std::array<bool, bins> used{};
		for ( size_t face = first; face < size_t( first ) + count; ++face ) {
			for ( auto index : skin.faces[face].v ) {
				const auto& v = skin.points.at( index );
				const Box b = folded( v );
				const auto insert = [&]( int slot, int link, float t ) {
					auto& g = pending[slot];
					if ( !used[slot] ) {
						used[slot] = true;
						g = { b, link, t, t };
					} else {
						g.bind.add( b );
						g.low = std::min( g.low, t );
						g.high = std::max( g.high, t );
					}
				};
				const float w = std::abs( v.uv.x );
				if ( w == 0.f ) {
					insert( 0, -1, -1.f );
					continue;
				}
				const int digit = int( v.uv.y ) - 200;
				const int joint = int( w );
				const float u = w - float( joint );
				const auto addDigit = [&]( int d ) {
					const int link = 3 * d + joint - int( u == 0.f );
					const int slot = 1 + 3 * link + ( u == 0.f ? 0 : u < .5f ? 1 : 2 );
					insert( slot, link, u == 0.f ? -1.f : u );
				};
				addDigit( digit );
				// fingerPoint mixes two independently rotated material points.
				if ( digit < 9 && v.uv.y > float( 200 + digit ) )
					addDigit( digit + 1 );
			}
		}
		if ( groups.size() > UINT32_MAX - bins || patches.size() >= UINT32_MAX )
			throw std::length_error( "Too many palm groups" );
		const auto begin = uint32_t( groups.size() );
		for ( unsigned i = 0; i < bins; ++i )
			if ( used[i] )
				groups.push_back( pending[i] );
		patches.push_back( { begin, uint32_t( groups.size() ) - begin } );
		return uint32_t( patches.size() - 1 );
	}

	void fit( const combat::StrikingSkin& skin, uint32_t facesPerPatch ) {
		if ( !facesPerPatch || skin.faces.size() > UINT32_MAX )
			throw std::invalid_argument( "Invalid palm partition" );
		patches.clear();
		groups.clear();
		for ( size_t i = 0; i < skin.faces.size(); i += facesPerPatch )
			append( skin, uint32_t( i ), std::min( facesPerPatch, uint32_t( skin.faces.size() - i ) ) );
	}
	size_t size() const { return patches.size(); }

	combat::MovingBounds bounds( uint32_t patch, int n, const auto& low, const auto& high ) const {
		if ( unsigned( n ) >= 2 )
			throw std::invalid_argument( "Invalid palm side" );
		const auto& span = patches.at( patch );
		combat::MovingBounds result;
		result.from = endpoint( span, n, low );
		result.to = endpoint( span, n, high );
		return result;
	}

private:
	static Box folded( const Vertex& v ) {
		// Only retained hand skin and nail materials enter this index.
		// Reject new channels until they have an explicit displacement bound.
		const auto z = v.uv.z;
		if ( !( std::abs( v.uv.x ) <= 3.f && v.uv.y >= 200.f && v.uv.y <= 209.f &&
				simd_length_squared( v.p.xyz ) <= 1024.f * 1024.f && simd_length_squared( v.n.xyz ) <= 4.f ) )
			throw std::invalid_argument( "Invalid palm material coordinates" );
		const V3 p = v.p.xyz;
		if ( z <= 0.f || z == 352.f || z == 353.f )
			return { p, p };
		if ( !( z > 4.f && z < 324.f ) )
			throw std::invalid_argument( "Unbounded palm fold" );
		// All active sheet codes are a byte divided by 255 or convex
		// combinations of those channels. Include both signed extrema.
		const int slot = int( .125f * z + .5f );
		const V3 q = p + v.n.xyz * ( 1.54f * ( z - 8.f * float( slot ) ) * 1.00001f );
		return { simd_min( p, q ), simd_max( p, q ) };
	}

	// A loaded sample either takes the wrist shift or the pad warp.
	// The two supports are disjoint, so union their ranges before rotation.
	struct Pad {
		V3 centre, up, shift, positive, negative;
		float ceiling;
		Pad( int n, const Fingers& bones, const BodyLoad& load ) {
			const auto& h = bones.pad[n];
			centre = h.centre.xyz;
			up = h.up.xyz;
			shift = h.front.xyz * h.front.w + h.side.xyz * h.side.w;
			const float depth = load.pressure[n], curl = load.strain[n];
			const float bridge = curl * curl * curl;
			ceiling = 61.f + 9.f * bridge;
			const auto crown = h.front.xyz * ( 7.7f * curl + 6.5f * bridge - 4.7f * depth );
			// For |w| <= 1, |w| (1-w²)² <= 16/(25 sqrt(5)).
			// y = centreY + 64w and the other squared terms only shrink fall.
			const float spread =
				( 26.f * std::abs( bridge ) + 18.33f ) * std::abs( .131f * depth - .041f * curl );
			const auto width = simd_abs( h.side.xyz ) * spread;
			positive = simd_max( V3{}, crown ) + width;
			negative = simd_min( V3{}, crown ) - width;
		}
		Box loaded( Box b ) const {
			const V3 c = .5f * ( b.low + b.high ) - centre;
			const V3 e = .5f * ( b.high - b.low );
			const float z = simd_dot( c, up ), r = simd_dot( e, simd_abs( up ) ) + .01f;
			V3 lo{}, hi{};
			if ( z - r <= ceiling && z + r >= -103.f ) {
				lo = negative;
				hi = positive;
			}
			if ( z - r < -103.f ) {
				lo = simd_min( lo, shift );
				hi = simd_max( hi, shift );
			}
			return { b.low + lo, b.high + hi };
		}
	};

	static Box project( const Group& group, const Pad& pad, const Fingers& bones, const M4& frame, V3 rowSum ) {
		const auto b = pad.loaded( group.bind );
		const auto c = .5f * ( b.low + b.high ), e = .5f * ( b.high - b.low );
		auto transform = [&]( V3 p, V3 x, V3 y, V3 z ) {
			const auto centre = simd_mul( frame, simd_make_float4( p, 1.f ) ).xyz;
			const auto span = simd_abs( x ) * e.x + simd_abs( y ) * e.y + simd_abs( z ) * e.z;
			return Box{ centre - span, centre + span };
		};
		if ( group.link < 0 )
			return transform( c, frame.columns[0].xyz, frame.columns[1].xyz, frame.columns[2].xyz );
		const auto& link = bones.link[group.link];
		auto rigid = [&]( V3 p, const FingerLink& rotation ) {
			const auto axis = [&]( V3 basis ) {
				return simd_mul( frame, simd_make_float4( moveLink( basis, rotation, true ), 0.f ) ).xyz;
			};
			return transform( p, axis( V3{ 1, 0, 0 } ), axis( V3{ 0, 1, 0 } ), axis( V3{ 0, 0, 1 } ) );
		};
		if ( group.low < 0.f )
			return rigid( moveLink( c, link, false ), link );
		const auto a = group.link % 3 ? bones.link[group.link - 1].rotation : V4{ 0, 0, 0, 1 };
		const auto z = simd_dot( a, link.rotation ) < 0.f ? -link.rotation : link.rotation;
		const auto blend = [&]( float w ) { return simd_normalize( a + ( z - a ) * w ); };
		const auto local = c - link.pivot.xyz;
		const auto anchor = moveLink( link.pivot.xyz, link, false );
		const auto bent = [&]( V4 q ) {
			const FingerLink joint{ q, {}, {} };
			return rigid( anchor + moveLink( local, joint, true ), joint );
		};
		const auto q0 = blend( group.low );
		auto result = bent( q0 );
		if ( group.low != group.high ) {
			const auto q1 = blend( group.high );
			result.add( bent( q1 ) );
			// Shortest-hemisphere normalized lerp follows the same circular
			// arc as slerp, with different speed. Bound the whole arc by the
			// endpoint chord plus r * (1 - cos(half the rotation angle)).
			const float radius = simd_length( simd_abs( local ) + e );
			const auto error = rowSum * ( radius * std::max( 0.f, 1.f - simd_dot( q0, q1 ) ) );
			result.low -= error;
			result.high += error;
		}
		return result;
	}

	Box endpoint( Patch span, int n, const auto& palm ) const {
		const auto& frame = palm.frame;
		const auto sum = simd_abs( frame.columns[0].xyz ) + simd_abs( frame.columns[1].xyz ) +
						 simd_abs( frame.columns[2].xyz );
		const Pad pad( n, palm.pose, palm.load );
		auto box = project( groups[span.first], pad, palm.pose, frame, sum );
		for ( uint32_t i = 1; i < span.count; ++i )
			box.add( project( groups[span.first + i], pad, palm.pose, frame, sum ) );
		// Local rounding allowance for the bounded articulated palette,
		// plus the absolute final translation rounding in the chosen frame.
		const V3 error =
			.125f * sum + ( 8.f * std::numeric_limits<float>::epsilon() ) * simd_abs( frame.columns[3].xyz );
		return { box.low - error, box.high + error };
	}
};
} // namespace orra::applause
