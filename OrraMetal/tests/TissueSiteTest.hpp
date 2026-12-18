#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Characters/Nell/TissueSite.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <initializer_list>

namespace orra::tissue_test {
// Audit indexed triangles, including their actual motion groups and normals.
// A site present only on an unused corner cannot satisfy a required layer.
// Mixed boundaries inherit their material and tissue from the same flat
// corner. At least one interior triangle must witness each family.
inline void check( Mesh& mesh, int actor, std::initializer_list<TissueSite> expected ) {
	if ( expected.size() == 0 )
		throw std::invalid_argument( "Empty tissue inventory" );
	auto inspect = [&]( TissueSite omit, bool report ) {
		std::array<unsigned, 7> inside{}, corners{};
		unsigned boundaries = 0;
		for ( size_t t = 0; t < mesh.indices.size(); t += 3 ) {
			int code = 0;
			bool same = true;
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto& v = mesh.vertices.at( mesh.indices.at( t + j ) );
				float signal = v.c.w;
				if ( !std::isfinite( signal ) )
					return false;
				int family = 0;
				if ( signal < 0 ) {
					if ( signal < -22.f || signal > -17.f || std::floor( signal ) != signal )
						return false;
					if ( v.p.w != 32 && v.p.w != 38 && v.p.w != 39 && v.p.w != 40 )
						return false;
					if ( !( simd_length_squared( v.n.xyz ) > .90f && simd_length_squared( v.n.xyz ) < 1.1f ) )
						return false;
					if ( v.uv.w != std::floor( v.uv.w ) || v.uv.w < 0 || v.uv.w > 4 )
						return false;
					family = int( -signal - 16 );
					if ( family == int( omit ) )
						family = 0;
				}
				if ( j == 0 )
					code = family;
				else if ( code != family )
					same = false;
				++corners[family];
			}
			if ( same )
				++inside[code];
			else
				++boundaries;
		}
		for ( unsigned j = 1; j < inside.size(); ++j ) {
			bool required = false;
			for ( auto f : expected )
				required |= unsigned( f ) == j;
			if ( required != bool( corners[j] ) || required != bool( inside[j] ) )
				return false;
		}
		if ( report )
			std::printf( "Tissue sites %d interior triangles %u %u %u %u %u %u, flat boundaries %u\n", actor,
						 inside[1], inside[2], inside[3], inside[4], inside[5], inside[6], boundaries );
		return true;
	};
	if ( !inspect( TissueSite::None, true ) )
		throw std::runtime_error( "Incomplete or invalid indexed tissue site" );
	if ( inspect( *expected.begin(), false ) )
		throw std::runtime_error( "Missing tissue layer accepted" );
	auto& source = mesh.vertices.at( mesh.indices.at( 0 ) );
	const auto light = source.c.w;
	source.c.w = -17.5f;
	bool accepted = inspect( TissueSite::None, false );
	source.c.w = light;
	if ( accepted )
		throw std::runtime_error( "Fractional tissue site accepted" );
}
} // namespace orra::tissue_test
