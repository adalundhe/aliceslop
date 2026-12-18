#pragma once
#include "Game/Enemies/Applause.hpp"
#include "Game/Combat/Injuries.hpp"
#include "Game/Characters/Nell/MarkSite.h"

namespace orra::applause {
// One palm, five rays in articulation order, one carpal bed. The listener
// carries a single seeing eye, a bony surround and an exposed vault.
inline uint8_t part( const Vertex& v ) {
	auto uv = v.uv;
	uv.x = std::abs( uv.x );
	if ( uv.w == 3.f )
		return uint8_t( applauseSite( uv, 0 ) );
	if ( uv.w != 1.f && uv.w != 2.f )
		throw std::invalid_argument( "Unknown Last Applause joint" );
	const int n = int( uv.w ) - 1;
	const float code = uv.y - float( 200 + 5 * n );
	if ( !( code >= 0.f && code <= 4.f && uv.x >= 0.f && uv.x <= 3.f ) || sectionCap( uv ) )
		throw std::invalid_argument( "Invalid hand contact chart" );
	const float up = simd_dot( v.p.xyz - palm( n ), simd_act( orient( suspension( n ) ), Z ) );
	return uint8_t( applauseSite( uv, up ) );
}
inline impact::Part anatomy( unsigned slot ) {
	using impact::Medium;
	// Local moving mass in kg, yielding and motor sensitivity are tuning
	// values for these free hands. Only a ray owns separable geometry.
	static constexpr impact::Part tissue[] = {
		{ Medium::Skin, 31.f, .83f, .83f, false }, // palm
		{ Medium::Skin, 5.1f, 1.09f, 1.07f, true }, { Medium::Skin, 5.6f, 1.f, 1.f, true },
		{ Medium::Skin, 4.8f, 1.12f, 1.12f, true }, { Medium::Skin, 3.4f, 1.24f, 1.19f, true },
		{ Medium::Skin, 6.2f, .97f, 1.06f, true },	{ Medium::Skin, 24.f, .94f, 1.08f, false },
		{ Medium::Skin, 17.f, .61f, .66f, false },	{ Medium::Skin, 1.6f, 1.72f, 1.43f, false },
		{ Medium::Skin, 8.7f, 1.34f, 1.21f, false } };
	if ( slot > 16 )
		throw std::out_of_range( "Unknown Last Applause anatomy" );
	return tissue[slot < 7 ? slot : slot - 7];
}
inline void bindInjury( Aim& aim, const impact::Injuries& injuries ) {
	aim.disabled = injuries.disabled();
	aim.detached = injuries.detached();
}
inline bool canStrike( int n, const Aim& aim ) {
	return n >= 0 && n < 2 && !( ( aim.disabled | aim.detached ) & ( 0x41u << ( 7 * n ) ) );
}
inline bool canStrikeDigit( int n, int i, const Aim& aim ) {
	return i >= 0 && i < 5 && canStrike( n, aim ) &&
		   !( ( aim.disabled | aim.detached ) & ( 1u << ( 7 * n + 1 + i ) ) );
}
inline bool canStrike( int n, V4 uv, const Fingers& bones ) {
	if ( n < 0 || n > 1 || uv.w != float( 1 + n ) || sectionCap( uv ) )
		return false;
	const unsigned mask = ( bones.disabled | bones.detached ) >> ( 7 * n );
	if ( mask & 0x41u )
		return false;
	if ( !( mask & 0x3eu ) || uv.x == 0.f )
		return true;
	// A web vertex can depend on both neighbours. A disabled ray may
	// still drape over an object but neither it nor its nail can strike.
	const float code = uv.y - float( 200 + 5 * n );
	if ( !( code >= 0.f && code <= 4.f ) )
		return false;
	const int k = int( code );
	return !( mask & ( ( code == float( k ) ? 1u : 3u ) << ( 1 + k ) ) );
}

struct RayControl {
	float power = 1, guard = 0, slack = 0;
};
struct PalmControl {
	RayControl ray[5]{};
	V3 response{};
	float support = 1;
};
// Sample the persistent part record. An evicted surface mark or a
// second camera submission can never restore a torn tendon.
inline PalmControl innervation( const impact::Injuries* injury, int n ) {
	PalmControl out;
	if ( !injury || !injury->active() )
		return out;
	const auto& bed = injury->part( 7 * n );
	const auto& heel = injury->part( 7 * n + 6 );
	const auto digit = [&]( int i ) -> const impact::Condition& { return injury->part( 7 * n + 1 + i ); };
	const auto loss = []( const impact::Condition& q ) { return q.disabled ? 1.f : q.inhibition; };
	const float root = impact::unionOf( loss( heel ), loss( bed ) );
	out.support = 1.f - root;
	// Weakness reduces local muscle excursion at every grade. Reserve
	// collapse of the whole reach for the loss of carpal support.
	// Squaring even a modest deficit displaced the next press by dozens
	// of centimetres, enough to drag its projected heel off a live crown.
	// Lateral and vertical recoil are controlled independently by
	// the impact transient. Suspension remains active until the
	// anatomy actually loses the ability to support a stroke.
	out.response.x = ( bed.disabled || heel.disabled ) ? 1.f : .013f * root * root;
	out.response.y = std::max( bed.shock, heel.shock );
	// Tendon bridges restrict independent release, most strongly around
	// the annular ray. The thumb retains its own saddle and opposition.
	constexpr float across[] = { -.67f, -.24f, .39f, 1.f, -1.f };
	constexpr float radial[] = { 0.f, .13f, .27f, .19f, 0.f };
	constexpr float ulnar[] = { .07f, .18f, .21f, 0.f, 0.f };
	for ( int i = 0; i < 5; ++i ) {
		const auto& q = digit( i );
		const auto neighbours = [&]( auto sample ) {
			return ( radial[i] ? radial[i] * sample( digit( i - 1 ) ) : 0.f ) +
				   ( ulnar[i] ? ulnar[i] * sample( digit( i + 1 ) ) : 0.f );
		};
		const float adjacent = neighbours( loss );
		const float flare = neighbours( []( const auto& c ) { return c.shock; } );
		auto& path = out.ray[i];
		path.power = out.support * ( 1.f - loss( q ) ) * ( 1.f - adjacent );
		path.slack = 1.f - out.support * ( 1.f - loss( q ) );
		path.guard = std::min( 1.f, flare + .46f * q.shock + .29f * bed.shock + .18f * heel.shock );
		out.response.y = std::max( out.response.y, .69f * q.shock );
		out.response.z += across[i] * q.shock;
	}
	out.response.z = std::clamp( out.response.z, -1.f, 1.f );
	return out;
}
} // namespace orra::applause
