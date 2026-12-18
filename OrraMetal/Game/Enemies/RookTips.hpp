#pragma once
#include "Game/Enemies/RookRig.hpp"

namespace orra::rook {
// Digit II, III, IV, hallux. Last two cross sections of the horny claw.
// These centreline samples are checked against the actual indexed mesh
// on ingestion. They are transformed by the same function as its sites.
struct Claw {
	int link;
	V3 end, curve;
};
constexpr std::array<Claw, 8> claws = {
	{ { 32, { 5.445490f, -4.622523f, -10.399505f }, { 6.688609f, -4.790115f, -7.951418f } },
	  { 20, { 4.026851f, -.19f, -11.879590f }, { 6.141223f, -.154280f, -9.574761f } },
	  { 33, { 5.445490f, 4.242523f, -10.399505f }, { 6.688609f, 4.481555f, -7.951418f } },
	  { 22, { -2.336569f, -.47f, -12.815307f }, { -5.253463f, -.381640f, -10.919890f } },
	  { 34, { 5.445490f, -4.242523f, -10.399505f }, { 6.688609f, -4.481555f, -7.951418f } },
	  { 21, { 4.026851f, .19f, -11.879590f }, { 6.141223f, .154280f, -9.574761f } },
	  { 35, { 5.445490f, 4.622523f, -10.399505f }, { 6.688609f, 4.790115f, -7.951418f } },
	  { 23, { -2.336569f, .47f, -12.815307f }, { -5.253463f, .381640f, -10.919890f } } } };
// Indexed ORK1 samples. The bill has three points on the upper sheath
// and one on the lower rim. Each wing gets three leading edge stations,
// one on the alula and two on primary seven. Radii are margins in cm.
struct Witness {
	uint32_t index;
	int link, material;
	float radiusCm;
	V3 local, normal;
};
constexpr std::array<Witness, 16> rim = { {
	{ 126011, 2, 57, 0.160f, { 78.769997f, -11.040000f, -29.321106f }, { -0.988765f, 0.000000f, -0.149481f } },
	{ 125518, 2, 57, 0.800f, { 73.917458f, -6.132866f, -15.693356f }, { -0.771267f, 0.078823f, -0.631612f } },
	{ 124841, 2, 57, 1.100f, { 63.417561f, -3.574815f, -8.515086f }, { -0.059796f, 0.024347f, -0.997914f } },
	{ 130148, 3, 57, 0.290f, { 59.599998f, 2.016987f, -6.520392f }, { 0.425465f, -0.896002f, -0.127121f } },
	{ 36197, 30, 55, 2.310f, { 17.758621f, -12.940399f, -2.761428f }, { -0.122464f, -0.921690f, -0.368089f } },
	{ 45465, 30, 55, 2.660f, { 42.669964f, -13.934085f, -4.172653f }, { -0.211206f, -0.973883f, -0.083331f } },
	{ 46426, 30, 55, 2.050f, { 63.835060f, -12.837218f, -3.659893f }, { -0.235530f, -0.963410f, -0.127931f } },
	{ 47626, 24, 56, 1.160f, { 21.101959f, 0.448517f, 0.834399f }, { 0.268269f, -0.205347f, 0.941204f } },
	{ 62502, 56, 56, 0.890f, { 70.302483f, -0.828400f, 1.287725f }, { 0.168043f, 0.104745f, 0.980199f } },
	{ 62225, 56, 56, 0.630f, { 118.316139f, 1.302375f, -2.581208f }, { 0.156324f, 0.000238f, 0.987706f } },
	{ 78386, 31, 55, 2.310f, { 19.246038f, -12.821365f, -2.737442f }, { 0.577589f, -0.791522f, -0.199708f } },
	{ 79475, 31, 55, 2.660f, { 43.577137f, -13.762413f, -3.871626f }, { -0.194736f, -0.980737f, -0.015257f } },
	{ 80435, 31, 55, 2.050f, { 64.739189f, -13.152364f, -2.765923f }, { -0.099065f, -0.991259f, -0.087128f } },
	{ 83379, 25, 56, 1.160f, { 20.685169f, 0.695311f, 0.937634f }, { 0.270738f, 0.157454f, 0.949689f } },
	{ 98549, 76, 56, 0.890f, { 70.816895f, 0.828400f, 1.287725f }, { 0.166996f, -0.108343f, 0.979987f } },
	{ 98267, 76, 56, 0.630f, { 119.144737f, -1.769114f, -2.698473f }, { 0.156840f, -0.138507f, 0.977863f } },
} };
constexpr unsigned clawCount = 2 * unsigned( claws.size() );
constexpr unsigned probeCount = clawCount + unsigned( rim.size() );
inline Witness probe( unsigned n ) {
	if ( n >= clawCount )
		return rim.at( n - clawCount );
	const auto& c = claws[n / 2];
	const V3 normal = simd_normalize( c.end - c.curve );
	const bool pad = n % 2 != 0;
	return { UINT32_MAX, c.link, 57, pad ? .54f : .07f, pad ? c.curve : c.end, normal };
}
inline V3 site( const Fingers& f, int bone, V3 local ) {
	return rookPoint( local, up, V4{ 0, 0, float( bone ), 1 }, f, false );
}
} // namespace orra::rook
