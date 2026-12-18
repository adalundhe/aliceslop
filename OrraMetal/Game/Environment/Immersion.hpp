#pragma once
#include "Resources/Generated/DriftStock.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>

// Horizontal section through the loaded Maya shape. All lengths in cm,
// water level relative to the mounting origin. X along the midrib,
// +Z along the stock normal. A tilted or folded body requires another
// section. This is geometric displacement only, without retained air,
// contact forces, water density or an assumption about wet mass.
namespace orra::environment::immersion {
inline constexpr size_t columns = 128, stages = 32;
struct Section {
	float lengthCm, widthCm, lowCm, highCm, planCm2, volumeCm3;
	std::array<uint16_t, columns + 1> fill;
};
struct Shape {
	double lengthCm, widthCm, lowCm, highCm, planCm2, volumeCm3;
	double displacedCm3( double levelCm ) const {
		if ( !std::isfinite( levelCm ) )
			throw std::invalid_argument( "Invalid immersion level" );
		if ( levelCm <= lowCm )
			return 0;
		if ( levelCm >= highCm )
			return volumeCm3;
		const double x = columns * ( ( levelCm - lowCm ) / ( highCm - lowCm ) );
		const size_t j = std::min( size_t( x ), columns - 1 );
		return std::lerp( knot( j ), knot( j + 1 ), x - double( j ) );
	}
	// Left inverse. More than the entire skin can displace means no
	// solution. Do not silently turn a sinking object into a float.
	std::optional<double> levelCm( double requiredCm3 ) const {
		if ( !( requiredCm3 >= 0 && requiredCm3 <= volumeCm3 ) )
			return {};
		if ( requiredCm3 == 0 )
			return lowCm;
		if ( requiredCm3 == volumeCm3 )
			return highCm;
		size_t a = 0, b = columns;
		while ( b > a + 1 ) {
			auto m = ( a + b ) / 2;
			if ( knot( m ) < requiredCm3 )
				a = m;
			else
				b = m;
		}
		const double first = knot( a ), second = knot( b );
		return std::lerp( lowCm, highCm, ( a + ( requiredCm3 - first ) / ( second - first ) ) / columns );
	}

private:
	friend struct Profile;
	const Section *a, *b;
	double weight;
	Shape( const Section& left, const Section& right, double t )
		: lengthCm( std::lerp( left.lengthCm, right.lengthCm, t ) ),
		  widthCm( std::lerp( left.widthCm, right.widthCm, t ) ),
		  lowCm( std::lerp( left.lowCm, right.lowCm, t ) ), highCm( std::lerp( left.highCm, right.highCm, t ) ),
		  planCm2( std::lerp( left.planCm2, right.planCm2, t ) ),
		  volumeCm3( std::lerp( left.volumeCm3, right.volumeCm3, t ) ), a( &left ), b( &right ), weight( t ) {}
	double knot( size_t index ) const {
		if ( index == columns )
			return volumeCm3;
		return ( std::lerp( a->fill[index], b->fill[index], weight ) / 65535. ) * volumeCm3;
	}
};
struct Profile {
	Uuid uuid;
	std::array<Section, stages + 1> table;
	Shape at( double saturation ) const& {
		if ( !( saturation >= 0. && saturation <= 1. ) )
			throw std::invalid_argument( "Invalid saturation" );
		const auto x = stages * saturation;
		const auto i = std::min( size_t( x ), stages - 1 );
		return Shape( table[i], table[i + 1], x - i );
	}
	Shape at( double ) const&& = delete;
};
#ifndef ORRA_WRITE_IMMERSION
#include "Game/Environment/Immersion.inl"
inline constexpr const Profile* find( Uuid id ) {
	for ( const auto& p : profiles )
		if ( p.uuid == id )
			return &p;
	return nullptr;
}
consteval bool coherent() {
	if ( profiles.size() != resources::DriftStock::all.size() )
		return false;
	for ( const auto& stock : resources::DriftStock::all ) {
		const auto* p = find( stock.uuid );
		if ( !p )
			return false;
		auto error = p->table.front().volumeCm3 - stock.data.displacedCm3;
		if ( error > 2.e-4f || error < -2.e-4f )
			return false;
		for ( const auto& row : p->table ) {
			if ( !( row.highCm > row.lowCm && row.lengthCm > 0 && row.widthCm > 0 && row.planCm2 > 0 &&
					row.volumeCm3 > 0 && row.planCm2 <= row.widthCm * row.lengthCm ) )
				return false;
			if ( row.fill.front() != 0 || row.fill.back() != 65535 ||
				 !std::is_sorted( row.fill.begin(), row.fill.end() ) )
				return false;
		}
	}
	return true;
}
static_assert( coherent(), "Rebuild the water sections against the current stock" );
#endif
} // namespace orra::environment::immersion
