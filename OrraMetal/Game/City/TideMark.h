#pragma once

// Only the wetted side of a registered wall, pile or strake owns a datum.
// Keeping this tag independent of the wood chart preserves board, splice,
// end grain and historic stain coordinates. The input is immutable at rest.
namespace orra::shore {
#ifdef __METAL_VERSION__
constant float centre = 16384.f;
#else
constexpr float centre = 16384.f;
#endif
// A registered bank also carries its owner's one-based local liquid
// ordinal. The sign keeps this distinct from unbound material samples.
// Both fields stay flat across each face. No grain coordinate or colour
// participates. Check representability at registration, never round a bed.
inline unsigned owner( float label ) {
	if ( !( label <= -centre + 4096.f && label >= -2048.f * centre - 4096.f ) )
		return 0;
	return unsigned( -label / centre + .5f );
}
inline float attached( float datum, unsigned ordinal ) {
	return -( centre * float( ordinal ) + datum );
}
inline float level( float label ) {
	return label < 0.f ? -label - centre * float( owner( label ) ) : label - centre;
}
inline bool marked( float mat, float label ) {
	if ( mat != 43.f && mat != 47.f )
		return false;
	if ( label < 0.f && !owner( label ) )
		return false;
	const float z = level( label );
	return z >= -4096.f && z <= 4096.f;
}
inline float stock( float mat, float label ) {
	return marked( mat, label ) ? ( mat == 43.f ? 8.f : 10.f ) : label;
}
} // namespace orra::shore
