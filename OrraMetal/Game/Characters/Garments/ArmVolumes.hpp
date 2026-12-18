#pragma once
#include "Game/Characters/Nell/Rig.hpp"
#include "Resources/Generated/ArmSurface.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <stdexcept>

// Fitted near-field volumes for pressure on a soft garment. Endpoints
// and bounds are facing centimetres. No retained pose or pressure here.
// Use the submitted mesh for body penetration and contact acceptance.
namespace orra::armvolume {
enum class Feature : uint8_t { Finger, Palm, Cuff, Sleeve, Mount };
struct Capsule {
	V3 a, b;
	float ra, rb;
	Feature feature;
	uint8_t side, digit;
};
struct Disc {
	V3 centre{}, normal{};
	float radius{}, halfHeight{};
};
struct Hand {
	static constexpr unsigned capacity = 24;
	V3 lo{ 1.e6f, 1.e6f, 1.e6f }, hi{ -1.e6f, -1.e6f, -1.e6f };
	std::array<Capsule, capacity> capsules{};
	unsigned count{};
	Disc mount{};
	std::span<const Capsule> parts() const { return { capsules.data(), count }; }
	void include( V3 p, V3 radius ) {
		lo = simd_min( lo, p - radius );
		hi = simd_max( hi, p + radius );
	}
};
struct Pair {
	Hand side[2];
};

namespace detail {
inline constexpr unsigned rim = 5;
constexpr bool layout() {
	unsigned tally[2][6]{}, fingers[2][5]{};
	for ( const auto& entry : resources::ArmSurface::all ) {
		const auto& v = entry.data;
		if ( v.side > 1 || v.feature > rim || v.linkA > 20 || v.linkB > 20 || v.wristA16 > 65535 ||
			 v.wristB16 > 65535 || !( v.raCm > 0 && v.rbCm > 0 && v.raCm < 20 && v.rbCm < 20 ) )
			return false;
		if ( v.feature == unsigned( Feature::Finger ) ) {
			if ( v.digit >= 5 || v.linkA / 4 != v.digit || v.linkB / 4 != v.digit )
				return false;
			++fingers[v.side][v.digit];
		} else if ( v.digit != 255 )
			return false;
		++tally[v.side][v.feature];
	}
	for ( unsigned i = 0; i < 2; ++i ) {
		for ( unsigned n : fingers[i] )
			if ( n != 3 )
				return false;
		if ( tally[i][1] != 4 || tally[i][2] != 1 || tally[i][3] != 1 || tally[i][4] != 3 ||
			 tally[i][rim] != 1 - i )
			return false;
	}
	return Hand::capacity == 24;
}
static_assert( layout(), "Missing or invalid arm pressure sites" );
inline HandJoint palm( const HandBasis& h, uint32_t wrist ) {
	return handBlend( h, { 0, 0, 20, 0, static_cast<unsigned short>( wrist ), 0 } );
}
} // namespace detail
inline Pair sample( const Rig& rig ) {
	Pair current{};
	for ( const auto& entry : resources::ArmSurface::all ) {
		const auto& p = entry.data;
		auto& out = current.side[p.side];
		const auto& hand = rig.hands.side[p.side];
		const bool palm = p.feature == unsigned( Feature::Palm );
		const auto a = handPoint( palm ? detail::palm( hand, p.wristA16 ) : hand.bone[p.linkA], p.aCm );
		const auto b = handPoint( palm ? detail::palm( hand, p.wristB16 ) : hand.bone[p.linkB], p.bCm );
		if ( p.feature == detail::rim ) {
			const auto axis = b - a;
			const auto length = simd_length( axis );
			if ( !( length > .0001f ) )
				throw std::invalid_argument( "Degenerate arm fitting" );
			const auto n = axis / length;
			out.mount = { .5f * ( a + b ), n, p.raCm, .5f * length };
			V3 extent;
			for ( unsigned k = 0; k < 3; ++k ) {
				const auto radial = std::sqrt( std::max( 0.f, 1.f - n[k] * n[k] ) );
				extent[k] = radial * p.raCm + std::abs( n[k] ) * out.mount.halfHeight;
			}
			out.include( out.mount.centre, extent );
			continue;
		}
		out.capsules[out.count++] = {
			a, b, p.raCm, p.rbCm, static_cast<Feature>( p.feature ), uint8_t( p.side ), uint8_t( p.digit ) };
		out.include( a, { p.raCm, p.raCm, p.raCm } );
		out.include( b, { p.rbCm, p.rbCm, p.rbCm } );
	}
	return current;
}
} // namespace orra::armvolume
