#pragma once
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Nell/SkeletonBind.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <string>

namespace orra::study {
// Offline measurement, independent of camera, renderer, gameplay and save
// state. The sole purpose of this format is to bring *settled* joints into
// the DCC. Rig output can never be supplied as an animation or command.
class Landmarks {
	std::ofstream out;
	unsigned prior{};
	bool ready{};

public:
	explicit Landmarks( const std::filesystem::path& file ) {
		if ( std::filesystem::exists( file ) )
			throw std::invalid_argument( "Existing measurement" );
		out.exceptions( std::ios::badbit | std::ios::failbit );
		out.open( file );
		out << std::setprecision( 9 ) << "OrraLandmarks 1 " << SimulationHz << " cm Z\n";
	}
	void sample( const Rig& r, unsigned step ) {
		if ( ready && step != prior + 1 )
			throw std::invalid_argument( "Gap in measured pose" );
		// Write local cm separately, before world heading and metre tile
		// origin. Distant sites retain sub-millimetre detail.
		out << step << ' ' << r.position.x << ' ' << r.position.y << ' ' << r.position.z << ' ' << r.yaw;
		auto p = [&]( V3 v ) {
			if ( !std::isfinite( simd_length_squared( v ) ) )
				throw std::invalid_argument( "Invalid measurement" );
			out << ' ' << v.x << ' ' << v.y << ' ' << v.z;
		};
		const auto station = [&]( unsigned bone, V3 bind ) {
			p( simd_mul( r.bones[bone], simd_make_float4( bind, 1.f ) ).xyz );
		};
		const auto& b = skeleton::centre<>;
		station( 0, b.hipCentre );
		station( 0, b.waist );
		station( 16, b.lumbar );
		station( 17, b.ribs );
		station( 15, b.neck );
		station( 2, b.head );
		station( 2, b.headTail );
		for ( int side : { 0, 1 } ) {
			auto& s = skeleton::side<>( side );
			const int arm = 3 + side * 3, leg = 9 + side * 3;
			station( 1, s.clavicle );
			station( arm, s.shoulder );
			station( arm + 1, s.elbow );
			station( arm + 2, s.wrist );
			station( arm + 2, s.handTail );
			station( leg, s.hip );
			station( leg + 1, s.knee );
			station( leg + 2, s.ankle );
			station( leg + 2, s.bootTail );
			for ( int d = 0; d < 5; d++ )
				for ( int j = 0; j < ( d ? 4 : 3 ); j++ )
					p( r.digitCm( side, d, j ) );
		}
		out << '\n';
		prior = step;
		ready = true;
	}
	void finish() {
		if ( !ready )
			throw std::runtime_error( "Empty measurement" );
		out.flush();
		out.close();
	}
};
} // namespace orra::study
