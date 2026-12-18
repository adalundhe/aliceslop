#pragma once
#ifdef __METAL_VERSION__
namespace fixture {
#else
namespace orra::fixture {
#endif

// An isotropic residual plus a normalized cosine-power lobe in the
// direction of the opening. Mean power over the sphere is exactly one.
struct Beam {
	float fraction;
	unsigned power;
};

// Only decode the finite, checked records produced by direction().
inline Beam decode( float record ) {
	const unsigned power = unsigned( record );
	return { 2.f * ( record - float( power ) ), power };
}

inline float distribution( Beam b, float cosine ) {
	float t = cosine > 1.f ? 1.f : ( cosine > 0.f ? cosine : 0.f );
	if ( b.power > 1 )
		t *= t;
	if ( b.power > 2 )
		t *= t;
	if ( b.power > 4 )
		t *= t;
	return 1.f + b.fraction * ( float( 2u * ( b.power + 1u ) ) * t - 1.f );
}
}

#ifdef __METAL_VERSION__
namespace fixture {
// One-based glass identity is independent of the visible light bins.
// A disabled mantle remains a solid visible piece of glass.
inline float serviceGain( const device float4* lamps, uint count, uint offset, uint emitter ) {
	if ( !offset || !emitter || emitter > count )
		return 1.f;
	return reinterpret_cast<const device float*>( lamps )[offset + emitter - 1u];
}
// Positions are followed by one half4 per source, padded up to a full
// vector. The angular records start on a float4 boundary for odd counts.
inline float4 direction( const device float4* lamps, uint count, uint slot ) {
	return lamps[count + ( count + 1u ) / 2u + slot];
}
inline float outgoing( float4 record, float3 ray ) {
	return distribution( decode( record.w ), dot( record.xyz, ray ) );
}
} // namespace fixture
#endif
