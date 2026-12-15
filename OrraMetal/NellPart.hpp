#pragma once
#include "RootFill.hpp"
#include "Filament.hpp"
#include <algorithm>
#include <cmath>

namespace orra {
// Head bind centimetres. Project the curved part onto an oblique plane with
// lateral coordinate y. The 14 sections describe the measured NG03 banks,
// in the direction from crown to frontal hairline, not camera coordinates.
struct NellPart {
	// The median measured NG03 shaft is about .0075 cm across. Subdivide only the broader drawn sections.
	static constexpr FibreProfile filament{ .012f, .012f, .055f };
	static constexpr float probeLength = .6f, minimumDeparture = .26f, edgeVariance = .19f;
	static constexpr V3 origin{ 0, 0, 163 };
	static constexpr V3 along{ .832050294f, 0, -.554700196f }, across{ 0, 1, 0 },
		normal{ .554700196f, 0, .832050294f };
	static constexpr float first = -.23f, last = 7.84f;
	static constexpr float spread = .10f, targetPitch = .0036f, bound = 3.8f;
	static constexpr unsigned minimum = 14, minimumBundle = 80, seed = 81203;
	static constexpr unsigned steps = 23;
	static constexpr RootSpacing spacing{ 1.56f, 1.08f, .24f };
	static constexpr RootReach reach{ .89f, 5.57f, 8.14f, .36f };
	static constexpr float interleave = .31f;
	static constexpr float shortest = 1.12f, longest = 2.15f;
	static constexpr float down = .96f;
	static constexpr float tilt = .076f, lift = .154f;
	static bool skin( const Vertex& v ) {
		return v.p.w == 11.f && v.uv.w == 4.f && v.uv.z < 0.f && v.p.z > 158.73f;
	}
	static bool near( const Knot& q ) {
		return q.p.z > 159.3f && std::abs( q.p.y + .268f + .15f * q.p.x ) < .8f;
	}
	static bool possible( const Knot& q ) { return q.d.w >= 2.f && anchor( q ); }
	static bool anchor( const Knot& q ) {
		return q.p.z > 159.75f && q.p.x > .7f && q.p.x < 8.32f &&
			   std::abs( q.p.y + .268f + .15f * q.p.x ) < .37f;
	}
	static V2 line( float alongCm ) {
		// Centre, then half the skin interval. Adapt the fit to small
		// overlaps of the authored combs. Keep each original material pin.
		static constexpr V3 station[] = {
			{ -.17f, -.487f, .036f },	{ .192f, -.572f, .035f },	{ .807f, -.762f, .033f },
			{ 1.465f, -.844f, .055f },	{ 1.959f, -.949f, .043f },	{ 2.499f, -.926f, .033f },
			{ 3.169f, -1.074f, .034f }, { 3.799f, -1.149f, .052f }, { 4.616f, -1.287f, .057f },
			{ 5.402f, -1.309f, .033f }, { 6.157f, -1.321f, .052f }, { 6.752f, -1.451f, .065f },
			{ 7.296f, -1.438f, .047f }, { 7.756f, -1.468f, .062f } };
		unsigned j = 1;
		while ( j + 1 < std::size( station ) && station[j].x < alongCm )
			++j;
		const V3 a = station[j - 1], b = station[j];
		const float t = std::clamp( ( alongCm - a.x ) / ( b.x - a.x ), 0.f, 1.f );
		return a.yz + t * ( b.yz - a.yz );
	}
};
inline RootBinding appendRoots( Groom& groom, const Mesh& fitted, unsigned firstDonor = 0 ) {
	return RootFill<NellPart>( fitted ).append( groom, firstDonor );
}
} // namespace orra
