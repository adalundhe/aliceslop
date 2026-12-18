#pragma once
#include "Game/Runtime/Shared.h"
#include "Game/Graphs/Generated/StormResponse.hpp"
#include "Resources/Generated/StormLight.hpp"
#include <bit>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <stdexcept>

namespace orra::lighting {
using Emission = resources::StormLight::Data;
// The simulation supplies a receiver-attenuated pulse. It owns the event,
// the clock and the delayed sound. No oscillator or weather state here.
struct Discharge {
	V3 worldCm{};
	uint32_t id = 0;
	float level = 0, storm = 0;
	graph::StormResponse::Outputs flux{};
	Discharge() = default;
	template <class Climate>
	explicit Discharge( const Climate& air,
						const Emission& material = resources::StormLight::CloudToGround.data ) {
		if ( air.lightning == 0.f )
			return;
		worldCm = air.strikeCm;
		id = air.strikeId;
		level = air.lightning;
		storm = air.storm;
		flux = graph::StormResponse::evaluate(
			{ level, storm, air.fog, material.incident, material.cloudReturn, material.mistReturn } );
	}
	template <class Climate> bool matches( const Climate& air ) const {
		if ( !valid( air ) || level != air.lightning )
			return false;
		return !level || ( id == air.strikeId && simd_equal( worldCm, air.strikeCm ) && storm == air.storm );
	}
	template <class Climate> static bool valid( const Climate& air ) {
		return air.storm >= 0.f && air.storm <= 1.f && air.lightning >= 0.f && air.lightning <= 1.f &&
			   ( !air.lightning || ( air.strikeId && std::isfinite( simd_length_squared( air.strikeCm ) ) ) );
	}
};
// The emissive tree and cloud term describe the same weather event. A
// single geometry build serves both the sky and all reflected ray origins.
class Channel {
	using Source = Resource<Emission>;
	struct Shape {
		uint32_t event = 0;
		float lengthCm = 0;
		uint64_t builds = 0;
	};
	// The renderer owns the fixed transfer cache. Entity state stays small.
	LightBranch branch[12]{};
	Instance<Emission, Shape> shape;
	struct Random {
		uint32_t bits;
		float next() {
			bits = 1664525u * bits + 1013904223u;
			uint32_t x = bits;
			x ^= x >> 16;
			x *= 0x7feb352du;
			x ^= x >> 15;
			x *= 0x846ca68bu;
			x ^= x >> 16;
			return float( x >> 8 ) * ( 1.f / 8388608.f ) - 1.f;
		}
		V2 scatter() { return { next(), next() }; }
	};
	// Half-step subdivision of an initial chord. Index space and the
	// seed are invariant under rebasing, resolution and frame cadence.
	template <size_t N> static void fracture( V3 ( &p )[N], float width, Random& r ) {
		static_assert( std::has_single_bit( N - 1 ) );
		for ( unsigned step = N - 1; step >= 2; step /= 2 ) {
			for ( unsigned i = 0; i < N - 1; i += step ) {
				V3 q = ( p[i] + p[i + step] ) * .5f;
				q.xy += width * r.scatter();
				p[i + step / 2] = q;
			}
			width *= .52f;
		}
	}
	static void bounds( LightBranch& branch, const V3* p, float strength ) {
		V3 lo = p[0], hi = lo;
		for ( unsigned i = 0; i <= 8; ++i ) {
			branch.node[i] = simd_make_float4( p[i], strength );
			lo = simd_min( lo, p[i] );
			hi = simd_max( hi, p[i] );
		}
		branch.sphere = simd_make_float4( .5f * ( lo + hi ), .5f * simd_length( hi - lo ) );
	}
	void construct( uint32_t id, float height, const Emission& a ) {
		Random random{ id };
		V3 trunk[65]{};
		trunk[64] = { 0, 0, height };
		fracture( trunk, height * a.fracture, random );
		for ( unsigned i = 0; i < 8; ++i )
			bounds( branch[i], trunk + i * 8, 1.f );
		for ( unsigned i = 0; i < 4; ++i ) {
			V3 fork[9];
			fork[0] = trunk[15 + i * 13 + unsigned( 2.5f * ( 1.f + random.next() ) )];
			float span = height * ( .089f + .035f * random.next() );
			V2 change = random.scatter();
			change.x += change.x > 0.f ? .51f : -.51f;
			fork[8] = fork[0] + simd_make_float3( change * span, -span );
			fracture( fork, span * .24f, random );
			bounds( branch[i + 8], fork, a.forkGain );
			for ( unsigned j = 1; j <= 8; ++j )
				branch[i + 8].node[j].w *= 1.f - float( j ) * .125f;
		}
	}

public:
	explicit Channel( const Source& resource = resources::StormLight::CloudToGround ) : shape( &resource ) {
		const auto& a = resource.data;
		if ( !( simd_all( a.incident > 0.f ) && std::isfinite( simd_reduce_add( a.incident ) ) &&
				a.cloudReturn >= 0.f && a.mistReturn > 0.f && a.radiantHeight > 0.f && a.radiantHeight <= 1.f &&
				a.channelWidthCm > 0.f && a.haloWidthCm > a.channelWidthCm && a.channelPeak > 0.f &&
				a.haloPeak >= 0.f && a.fracture > 0.f &&
				std::isfinite( a.cloudReturn + a.mistReturn + a.haloWidthCm + a.channelPeak + a.haloPeak ) &&
				a.fracture < .5f && a.forkGain >= 0.f && a.forkGain <= 1.f ) )
			throw std::invalid_argument( "Invalid discharge profile" );
	}
	Channel( Source&& ) = delete;
	uint64_t builds() const { return shape.state.builds; }
	V4 project( StrikeLight& light, const Discharge& strike, V3 origin, V3 receiver, float baseCm ) {
		if ( !strike.level ) {
			light.incident = {};
			light.cloud = {};
			return {};
		}
		const auto& a = shape.base->data;
		const float height = baseCm - strike.worldCm.z;
		if ( !( height > 0.f && std::isfinite( height ) && strike.id ) )
			throw std::invalid_argument( "Invalid storm channel" );
		if ( shape.state.event != strike.id || shape.state.lengthCm != height ) {
			construct( strike.id, height, a );
			shape.state.event = strike.id;
			shape.state.lengthCm = height;
			++shape.state.builds;
		}
		// A submitted set of constants may have a different storage address.
		std::memcpy( light.branch, branch, sizeof light.branch );
		light.source = simd_make_float4( strike.worldCm - origin, height );
		light.incident = simd_make_float4( strike.flux.incident, strike.level );
		light.cloud = simd_make_float4( strike.flux.cloud, strike.storm );
		light.shape = { a.channelWidthCm, a.haloWidthCm, a.channelPeak, a.haloPeak };
		V3 toward = light.source.xyz - receiver;
		toward.z += height * a.radiantHeight;
		if ( simd_length_squared( toward ) < .0001f )
			toward = V3{ 0, 0, 1 };
		return simd_make_float4( simd_normalize( toward ), strike.flux.scattered.y );
	}
};
} // namespace orra::lighting
