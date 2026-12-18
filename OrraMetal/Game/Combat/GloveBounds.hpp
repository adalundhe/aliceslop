#pragma once
#include "Game/Characters/Nell/HandSkin.h"
#include "Game/Characters/Nell/NellParts.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace orra::combat {
// Fit once after indexing a single hand's faces. Range addresses these
// immutable joint groups. Original face order, seam splits and exact
// ReceivingSkin::at evaluations stay with the caller.
struct GloveBounds {
	using Box = std::pair<V3, V3>;
	struct Range {
		uint32_t first = 0, count = 0;
		uint8_t side = 0;
	};

	Range append( const auto& skin, uint32_t firstFace, uint32_t count, uint32_t firstGlove,
				  std::span<const HandBind> bindings, std::span<const HandDelta> fields ) {
		if ( !count || firstFace >= skin.faces.size() || count > skin.faces.size() - firstFace ||
			 groups.size() > UINT32_MAX - slots )
			throw std::invalid_argument( "Invalid glove cluster" );
		const auto site = skin.faces[firstFace].site;
		if ( site != anatomy::HandL && site != anatomy::HandR )
			throw std::invalid_argument( "Expected one glove" );
		Range result{ uint32_t( groups.size() ), 0, uint8_t( site == anatomy::HandR ) };
		std::array<uint32_t, slots> index{};
		for ( size_t i = firstFace; i < size_t( firstFace ) + count; ++i ) {
			const auto& face = skin.faces[i];
			for ( uint32_t id : face.v ) {
				if ( face.site != site || id < firstGlove || id - firstGlove >= bindings.size() ||
					 skin.site( id ) != site )
					throw std::invalid_argument( "Mixed glove cluster" );
				const auto& b = bindings[id - firstGlove];
				if ( b.a >= joints || b.b >= joints || b.count > 8 ||
					 size_t( b.first ) + b.count > fields.size() )
					throw std::invalid_argument( "Invalid glove influences" );
				const auto p = skin.bind( id );
				if ( !std::isfinite( simd_length_squared( p ) ) )
					throw std::invalid_argument( "Nonfinite glove point" );

				// handBlend returns the original joint at either exact end.
				// Split interior blends at half weight to keep even orthogonal
				// quaternion pairs away from a zero middle control weight.
				const auto a = b.weight == 65535 ? b.b : b.a;
				const auto z = b.weight == 0 ? b.a : b.b;
				const uint16_t w = a == z ? 0 : b.weight;
				auto& slot = index[2 * ( a * joints + z ) + ( w >> 15 )];
				if ( !slot ) {
					groups.push_back( { p, p, {}, 0, w, w, a, z } );
					slot = ++result.count;
				}
				auto& group = groups[result.first + slot - 1];
				group.low = simd_min( group.low, p );
				group.high = simd_max( group.high, p );
				group.start = std::min( group.start, w );
				group.end = std::max( group.end, w );
				V3 sum{};
				for ( unsigned j = 0; j < b.count; ++j ) {
					const auto& c = fields[b.first + j];
					if ( c.channel < 0 || c.channel >= 26 )
						throw std::invalid_argument( "Invalid glove field" );
					sum += simd_abs( V3{ float( c.x ), float( c.y ), float( c.z ) } );
					group.channels |= 1u << c.channel;
				}
				// Sum before taking maxima. A channel may occur more than once.
				group.drive = simd_max( group.drive, sum * ( 1.f / 65536.f ) );
			}
		}
		return result;
	}

	// Return an enclosing box in the facing frame for this endpoint.
	// Transform each endpoint box separately before sweeping the chords.
	Box at( Range range, const HandPose& pose ) const {
		if ( range.side > 1 || !range.count || size_t( range.first ) + range.count > groups.size() )
			throw std::invalid_argument( "Unbound glove cluster" );
		const auto& h = pose.side[range.side];
		D low{ INFINITY, INFINITY, INFINITY }, high = -low;
		for ( uint32_t i = 0; i < range.count; ++i ) {
			const auto& g = groups[range.first + i];
			double gain = 0.;
			for ( auto bits = g.channels; bits; bits &= bits - 1 ) {
				const auto k = std::countr_zero( bits );
				const double v = h.gain[k / 4][k % 4];
				if ( !std::isfinite( v ) )
					throw std::invalid_argument( "Nonfinite glove gain" );
				gain = std::max( gain, std::abs( v ) );
			}
			const D p = wide( g.low ), q = wide( g.high ), centre = .5 * ( p + q );
			// Every corrected bind point lies inside this sphere. Rotation
			// preserves its radius for every normalized blend weight.
			const double radius = simd_length( .5 * ( q - p ) + gain * wide( g.drive ) );
			const auto a = joint( h.bone[g.a] );
			const double scale = simd_length( centre ) + radius;
			if ( g.a == g.b ) {
				// At exact endpoints handBlend skips normalization. The
				// linear part is (1-w)I + w R with w = dot(q,q).
				const double w = simd_dot( a.q, a.q );
				const double span = radius * ( std::abs( 1. - w ) + w ) + guard( scale, a, a );
				const D c = centre + offset( a, centre );
				low = simd_min( low, c - span );
				high = simd_max( high, c + span );
				continue;
			}

			auto b = joint( h.bone[g.b] );
			if ( handInner( h.bone[g.a].q, h.bone[g.b].q ) < 0.f ) {
				b.q = -b.q;
				b.d = -b.d;
			}
			auto mix = [&]( uint16_t weight ) {
				const double t = weight * ( 1.f / 65535.f );
				return Joint{ ( 1. - t ) * a.q + t * b.q, ( 1. - t ) * a.d + t * b.d };
			};
			const auto l = mix( g.start ), r = mix( g.end );
			const double span = radius + guard( scale, a, b );
			// With affine q,d the image of the centre is rational
			// quadratic. Its positive-weight Bernstein controls enclose
			// the full arc. Polarize the quadratic for the middle control.
			auto include = [&]( D numerator, double denominator ) {
				if ( !( denominator > .125 ) )
					throw std::logic_error( "Ill-conditioned glove blend" );
				const D c = centre + numerator / denominator;
				low = simd_min( low, c - span );
				high = simd_max( high, c + span );
			};
			const D x = offset( l, centre );
			include( x, simd_dot( l.q, l.q ) );
			if ( g.start == g.end )
				continue;
			const D y = offset( r, centre );
			include( y, simd_dot( r.q, r.q ) );
			const Joint sum{ l.q + r.q, l.d + r.d };
			include( .5 * ( offset( sum, centre ) - x - y ), simd_dot( l.q, r.q ) );
		}
		Box result{};
		for ( int i = 0; i < 3; ++i ) {
			result.first[i] = std::nextafter( float( low[i] ), -INFINITY );
			result.second[i] = std::nextafter( float( high[i] ), INFINITY );
		}
		return result;
	}

private:
	static constexpr unsigned joints = 21, slots = 2 * joints * joints;
	struct Group {
		V3 low, high, drive;
		uint32_t channels;
		uint16_t start, end, a, b;
	};
	std::vector<Group> groups;
	using D = simd_double3;
	struct Joint {
		simd_double4 q, d;
	};
	static D wide( V3 p ) { return __builtin_convertvector( p, D ); }
	static Joint joint( const HandJoint& h ) {
		Joint j{ __builtin_convertvector( h.q, simd_double4 ), __builtin_convertvector( h.d, simd_double4 ) };
		const double w = simd_dot( j.q, j.q );
		if ( !( w >= .5 && w <= 2. && std::isfinite( simd_dot( j.d, j.d ) ) ) )
			throw std::invalid_argument( "Invalid glove joint" );
		return j;
	}
	// Homogeneous quadratic part of HandSkin.h::handPoint. The rig
	// stores twice the dual part. No additional factor in translation.
	static D offset( const Joint& j, D p ) {
		const D q = j.q.xyz, d = j.d.xyz;
		return 2. * simd_cross( q, simd_cross( q, p ) + j.q.w * p ) + j.q.w * d - j.d.w * q +
			   simd_cross( q, d );
	}
	static double guard( double scale, const Joint& a, const Joint& b ) {
		// gloveGather uses h/(1+3400 h^2) along a unit normal. Its
		// absolute maximum is independent of both neighbouring vertices.
		const double fold = .5 / std::sqrt( 3400. );
		// Relative allowance for the float corrective sums, normalized
		// blend, turn and translation. Include both operands even when
		// a large dual translation cancels a large bind coordinate.
		const double size = scale + std::max( simd_length( a.d ), simd_length( b.d ) ) + fold;
		return fold + 512. * std::numeric_limits<float>::epsilon() * size;
	}
};
} // namespace orra::combat
