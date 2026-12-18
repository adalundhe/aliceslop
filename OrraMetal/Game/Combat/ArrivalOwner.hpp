#pragma once
#include "Game/Enemies/ApplauseHunt.hpp"
#include "Game/Physics/Driven.hpp"
#include "Game/Physics/Environmental.hpp"
#include "Game/City/StaticTile.hpp"
#include <span>
#include <tuple>
#include <type_traits>

namespace orra::physics {
struct Probe;
}

namespace orra::impact {
namespace arrival_owner {
// DriveFrame assigns independent station ranges to the worn body,
// forearm mounts and four tread samples on each side. Body ordinals
// are one-based within a part. A tread station can end in zero.
constexpr uint8_t wearer( uint16_t station ) noexcept {
	if ( station == 0x2000 || station == 0x2001 )
		return station == 0x2000 ? anatomy::CuffL : anatomy::CuffR;
	if ( ( station & 0xffe0u ) == 0x3000u ) {
		const unsigned k = station & 15u;
		if ( k == 0 || k == 1 || k == 2 || k == 9 )
			return ( station & 16u ) ? anatomy::FootR : anatomy::FootL;
		return UINT8_MAX;
	}
	const unsigned part = station >> 8, ordinal = station & 255u;
	return part < anatomy::Count && ordinal && ordinal <= applause::Receipt::capacity ? uint8_t( part )
																					  : UINT8_MAX;
}

// ArticulatedFrame preserves the original station number when a
// missing part removes probes. Never renumber surviving neighbours.
constexpr uint8_t palm( uint16_t station ) noexcept {
	constexpr unsigned perSide = std::tuple_size_v<decltype( applause::Hull::points )>;
	static_assert( perSide == 4 + 5 * 7 );
	const unsigned side = station >> 8, ordinal = station & 255u;
	if ( side > 1 || !ordinal || ordinal > perSide )
		return UINT8_MAX;
	const unsigned index = ordinal - 1;
	return uint8_t( 7 * side + ( index < 4 ? 0 : 1 + ( index - 4 ) / 7 ) );
}

struct Site {
	using Reply = uint8_t;
	uint64_t site;
	bool landing;
	auto measure( const physics::ContactPattern& pattern, physics::DriverAddress address ) const noexcept {
		using Result = fx::Result<Reply, physics::DriveFault>;
		// Group, nonzero 44-bit placement sequence and 16-bit station.
		const bool player = address.instance == nell;
		const uint64_t group = player ? 2u : 3u;
		const auto root = site & ~uint64_t{ 0xffff };
		if ( root != address.root || ( root >> 60 ) != group || root == ( group << 60 ) )
			return Result::failure( physics::DriveFault::Owner );
		const auto& expected = player ? physics::patterns::Receiver : physics::patterns::PairedPalm;
		if ( pattern.uuid != expected.uuid || physics::sampler( pattern ) != physics::sampler( expected ) ||
			 pattern.data.motionKey != expected.data.motionKey )
			return Result::failure( physics::DriveFault::Pattern );
		const auto station = uint16_t( site );
		if ( landing ) {
			if ( !player || station != UINT16_MAX )
				return Result::failure( physics::DriveFault::Station );
			return Result::success( UINT8_MAX );
		}
		const auto mapped = player ? wearer( station ) : palm( station );
		if ( mapped == UINT8_MAX )
			return Result::failure( physics::DriveFault::Station );
		return Result::success( mapped );
	}
};

// Physics chooses the static collider. Only the reserved fallback
// encodes the contact's own tile. An authored wall can span many tiles.
inline bool landingSource( const physics::Arrival& a ) noexcept {
	if ( ( a.source >> 60 ) != 1 )
		return false;
	constexpr uint64_t tile = 0x1fffull << 48;
	if ( ( a.source >> 48 ) != ( tile >> 48 ) )
		return uint32_t( a.source ) != 0;
	// Bound both axes before the checked conversion, including NaNs.
	constexpr float x = StaticTile::halfWidth * StaticTile::centimetres;
	constexpr float y = StaticTile::halfDepth * StaticTile::centimetres;
	const auto p = a.worldCm.xy;
	if ( !std::isfinite( p.x ) || !std::isfinite( p.y ) || !std::isfinite( a.worldCm.z ) )
		return false;
	if ( !( p.x >= -x && p.x < x && p.y >= -y && p.y < y ) )
		return a.source == tile;
	return a.source == ( tile | ( StaticTile::at( p ).index() + 1u ) );
}
} // namespace arrival_owner

// Read the component on the supplied generation. Never replace a
// retired address with a new resolution of the same persistent name.
// This overload validates the address only for dynamic arrivals.
inline bool currentSite( const Registry& world, Entity owner, const physics::Arrival& a ) noexcept {
	if ( !owner || !a.instance || world.resolve( a.instance ) != owner )
		return false;
	const bool landing = a.cause == physics::Arrival::Cause::Landing;
	if ( landing ) {
		if ( !a.appliedToRecipient || a.chart || a.part != UINT8_MAX || !arrival_owner::landingSource( a ) )
			return false;
	} else if ( a.cause != physics::Arrival::Cause::Dynamic )
		return false;
	using Site = arrival_owner::Site;
	const Site query{ a.site, landing };
	const auto mapped =
		owner.send( physics::ObservePose<Site>{ a.instance } ).run( Context<Site>{ world, query } );
	return mapped && mapped.value() == a.part;
}

// Deliver with World::drivenSites() from the completed step. A landing
// belongs to the whole placement and has no material sample. Dynamic
// contact requires one exact station, including after a detachment.
template <class P, size_t N>
	requires std::is_same_v<std::remove_const_t<P>, physics::Probe>
inline bool currentSite( const Registry& world, Entity owner, const physics::Arrival& a,
						 std::span<P, N> pose ) noexcept {
	if ( !currentSite( world, owner, a ) )
		return false;
	if ( a.cause == physics::Arrival::Cause::Landing )
		return true;
	bool present = false;
	for ( const auto& point : pose ) {
		if ( point.id != a.site )
			continue;
		if ( present || point.instance != a.instance || point.part != a.part )
			return false;
		present = true;
	}
	return present;
}
} // namespace orra::impact
