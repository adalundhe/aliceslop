#pragma once
#include "Game/Characters/Garments/Dress.hpp"
#include "Game/Physics/HangingSection.hpp"
#include "Game/Physics/HangingCarrier.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <cstdio>
namespace orra::reachChecks {
// A CPU query must see the same lowest actual point as the live vertex
// stream. In particular this includes tied scallops and both histories.
struct Check {
	using Reach = weave::FloorReach;
	struct Heights {
		std::array<float, Reach::lanes> low, coarse;
		Heights() {
			low.fill( 1.e6f );
			coarse.fill( 1.e6f );
		}
		void see( V3 p, float v, float u ) {
			unsigned c = weave::ShinSection::station( p );
			low[c] = std::min( low[c], v );
			coarse[c] = std::min( coarse[c], u );
		}
	};
	unsigned columns = 0, hits = 0, separate = 0;
	float worst = 0, exposed = 0;
	static void verify( bool condition, const char* reason ) {
		if ( !condition )
			throw std::runtime_error( reason );
	}
	static void courseCheck( const DressStudy& dress ) {
		using physics::cloth::CourseTension;
		auto plain = []( V3 q, float ) {
			return ClothSurface{ q, V3{ 1, 0, 0 }, V3{ 0, 1, 0 }, V3{ 0, 0, 1 } };
		};
		bool dropped = false;
		try {
			CourseTension<8> broken;
			broken.fit( 32, 70.f, 13.f, []( unsigned, unsigned ) { return V3{ 1, 0, 0 }; } );
		} catch ( const std::invalid_argument& ) {
			dropped = true;
		}
		verify( dropped, "Missing seam pull went undetected" );
		CourseTension<8> smaller;
		auto rest = []( unsigned k, unsigned j ) {
			const float theta = 2.f * float( M_PI ) * j / 32.f;
			const float radius = 14.f + 2.f * k + .4f * std::cos( 8 * theta );
			return V3{ radius * std::cos( theta ), radius * std::sin( theta ), 57.f - 13.f * k };
		};
		smaller.fit( 32, 70.f, 13.f, rest );
		V3 p[24]{}, change[24]{};
		smaller.pull( p, change, 1.10f, plain );
		for ( const auto& v : change )
			verify( simd_length_squared( v ) == 0.f, "Quiet seam changed on an unforced cut" );
		p[9] = V3{ 7, 6, 4 };
		const auto total = [&]() {
			float d = 0;
			for ( unsigned j = 0; j < 32; ++j )
				d += simd_distance( smaller.sampleCm( 1, j, p ), smaller.sampleCm( 1, ( j + 1 ) % 32, p ) );
			return d;
		};
		const float charged = total();
		smaller.pull( p, change, 1.10f, plain );
		for ( unsigned i = 0; i < 24; ++i )
			p[i] += .38f * change[i];
		verify( total() < charged - .01f, "Cut tension did not recover a stretched edge" );
		const V3 still[48]{};
		for ( unsigned j = 0; j < 3; ++j )
			for ( unsigned c = 0; c < 16; ++c )
				verify( dress.course.length( j, c ) > 0.f &&
							simd_length_squared( dress.course.sampleCm( j, c, still ) ) > 0.f,
						"Missing fitted course" );
	}
	static void carrierChecks() {
		using physics::cloth::HangingCarrier;
		using physics::cloth::SupportTravel;
		HangingCarrier belt;
		const M4 level = matrix_identity_float4x4;
		const auto advance = [&]( M4 frame, float altitude, bool cut = false ) {
			return belt.sample( frame, altitude, 90.f, 16.f, SimulationTick, cut );
		};
		const auto quiet = []( SupportTravel x ) {
			return simd_length_squared( x.rate ) == 0.f && simd_length_squared( x.change ) == 0.f;
		};
		verify( quiet( advance( level, 18.f ) ) && quiet( advance( level, 18.f ) ),
				"Static attachment gave cloth an impulse" );
		const auto first = advance( level, 19.f );
		const float expected = -std::expm1( -16.f * SimulationTick ) / SimulationTick;
		verify( std::abs( first.change.z - expected ) < .0005f &&
					std::abs( first.at( V2{ -18.f, 7.f } ).velocity.z - expected ) < .0005f,
				"Lost vertical motion with zero horizontal transport" );
		for ( int i = 2; i <= SimulationHz; ++i )
			(void)advance( level, 18.f + i );
		const auto cruise = advance( level, 19.f + SimulationHz );
		verify( std::abs( cruise.rate.z - SimulationHz ) < .001f && std::abs( cruise.change.z ) < .001f,
				"Uniform vertical motion continued to kick a free panel" );
		verify( advance( level, 18.f + SimulationHz ).change.z < -expected,
				"Missing reversal under a falling support" );
		verify( quiet( advance( level, -35.f, true ) ) && quiet( advance( level, -35.f ) ),
				"Leaked pre-cut support velocity" );
		M4 roll = level;
		const float sn = .1f, cs = std::sqrt( 1.f - sn * sn );
		roll.columns[1] = { 0, cs, sn, 0 };
		roll.columns[2] = { 0, -sn, cs, 0 };
		// Keep the attachment centre fixed. A vertical root-only signal
		// would put both folds in phase and erase the roll.
		const auto tilt = advance( roll, -35.f + ( 1.f - cs ) * 90.f );
		const auto a = tilt.at( V2{ 0, -18.f } ), b = tilt.at( V2{ 0, 18.f } );
		const float down = simd_dot( a.impulse, tilt.up ), up = simd_dot( b.impulse, tilt.up );
		verify( down < 0.f && up > 0.f && std::abs( up + down ) < .001f &&
					std::abs( up - 1.8f * expected ) < .001f,
				"Asymmetric attachment was replaced by shared root height" );
		for ( float sign : { -1.f, 1.f } ) {
			float point = 3.f * sign, entering = sign;
			physics::cloth::confine( -2.f, 2.f, point, entering );
			verify( point == 2.f * sign && entering == 0.f, "Height constraint returned inward momentum" );
			point = 3.f * sign;
			float leaving = -sign;
			physics::cloth::confine( -2.f, 2.f, point, leaving );
			verify( point == 2.f * sign && leaving == -sign, "Height constraint erased a separating motion" );
		}
		std::printf( "Support onset %.5f steady %.5f in-plane roll %.5f %.5f cm/s\n", expected, cruise.rate.z,
					 down, up );
	}
	static void supportSection() {
		using physics::cloth::HangingSection;
		const V2 pin{ 0, 0 };
		const std::array<float, 3> stops{ 4.f, 4.f + float( M_PI ) * .5f, 12.f };
		HangingSection<2> support;
		// Start with a vertical thread. Add a circle just touching the
		// horizontal approach and check the quarter-circle wrap.
		const auto removed = support.map( pin, stops );
		support.add( V2{ 4, -2 }, 2.f );
		const auto loaded = support.map( pin, stops );
		verify( simd_length( removed[2] - V2{ 0, -12 } ) < .00001f &&
					simd_length( loaded[0] - V2{ 4, 0 } ) < .00001f &&
					simd_length( loaded[1] - V2{ 4 + std::sqrt( 2.f ), -2 + std::sqrt( 2.f ) } ) < .00001f &&
					simd_length( loaded[2] - V2{ 6, float( M_PI ) - 10.f } ) < .00001f,
				"Lost tangent, rounded contact or free descent" );
		HangingSection<2> reversed;
		reversed.add( V2{ 2, -2 }, 1.f );
		reversed.add( V2{ 4, -2 }, 2.f );
		support.add( V2{ 2, -2 }, 1.f );
		const auto forward = support.map( pin, stops ), back = reversed.map( pin, stops );
		for ( unsigned k = 0; k < 3; ++k )
			verify( simd_length( forward[k] - back[k] ) < .00001f &&
						simd_length( forward[k] - loaded[k] ) < .00001f,
					"Hidden body support overrode outer contour" );
		bool invalid = false;
		try {
			(void)support.map( pin, std::array<float, 2>{ 3.f, 2.f } );
		} catch ( const std::invalid_argument& ) {
			invalid = true;
		}
		verify( invalid, "Accepted reversed material marks" );
	}
	void setup( const DressStudy& study ) {
		supportSection();
		courseCheck( study );
		carrierChecks();
		auto& shin = study.reach.shin;
		auto midpoint = shin.lining( 0, 50 );
		auto thigh = shin.lining( 0, 70 );
		verify( midpoint && thigh && *thigh > *midpoint + 2 && *midpoint >= 10.f && *midpoint < 13.f,
				"Missing change in fitted front radius" );
		verify( !shin.lining( 0, 0 ) && !shin.lining( 2, 30 ), "Extended lining below authored edge" );
		std::array<V3, 48> zero{};
		bool rejected = false;
		try {
			const std::array<V4, 48> open{};
			(void)study.reach.contact( study, matrix_identity_float4x4, zero, 0, .75f, {}, open );
		} catch ( const std::invalid_argument& ) {
			rejected = true;
		}
		verify( rejected, "Missing fine offsets passed reach test" );
		for ( float z : { 30.f, 42.f, 50.f, 55.f, 61.f, 70.f } ) {
			std::printf( "Shin %.1f cm", z );
			for ( unsigned c = 0; c < Reach::lanes; ++c )
				std::printf( " %.3f", shin.lining( c, z ).value_or( -1.f ) );
			std::printf( "\n" );
		}
	}
	void compare( unsigned tick, const DressStudy& study, const auto& probe, bool past, const Heights& truth,
				  float plane ) {
		std::array<V3, 48> strips;
		std::vector<V4> fine;
		fine.reserve( probe.cloth.data.size() );
		for ( const auto& v : probe.cloth.data )
			fine.push_back( past ? v.prior : v.now );
		const auto& skin = past ? probe.neck.prev : probe.neck.now;
		for ( unsigned i = 0; i < 48; ++i )
			strips[i] = skin.skirt[i].xyz;
		M4 seat = ( past ? probe.view.prev : probe.view.now ).bones[0];
		auto test = [&]( float threshold, bool artificial ) {
			const auto a = study.reach.coarse( study, seat, strips, plane, threshold, skin.skirt );
			const auto b = study.reach.contact( study, seat, strips, plane, threshold, fine, skin.skirt );
			auto check = [&]( const Reach::Contacts& contacts, const auto& expected ) {
				for ( unsigned c = 0; c < Reach::lanes; ++c ) {
					++columns;
					bool live = ( contacts.mask & ( 1u << c ) ) != 0;
					float y = expected[c];
					verify( y < 1.e5f, "Unobserved hanging sector" );
					if ( !live ) {
						verify( contacts.hit[c].site == 0 && y >= threshold - .0005f,
								"Signed support missed a threatened sector" );
						continue;
					}
					++hits;
					auto& p = contacts.hit[c];
					worst = std::max( worst, std::abs( p.clearanceCm - y ) );
					verify( y <= threshold + .0005f && p.layer >= DressStudy::Skirt &&
								p.layer < DressStudy::Cuts && weave::ShinSection::station( p.bind ) == c,
							"Support on a clear or unrelated sector" );
					verify( std::abs( p.clearanceCm - y ) < .0005f, "Floor estimate missed submitted mesh" );
				}
			};
			check( a, truth.coarse );
			check( b, truth.low );
			if ( !artificial && !past )
				std::printf( "Reach tick %u coarse %04x final %04x\n", tick, a.mask, b.mask );
			for ( unsigned c = 0; c < Reach::lanes; ++c ) {
				exposed = std::max( exposed, std::abs( truth.coarse[c] - truth.low[c] ) );
				separate += unsigned( ( b.mask & ( 1u << c ) ) && !( b.mask & ( 1u << ( ( c + 8 ) & 15 ) ) ) );
			}
		};
		test( .75f, false );
		// Vary a query threshold only. No transformation or pose override.
		// Require the profile to resolve the earliest contact in every sector
		// and to preserve an opposite free sector on a pitched support.
		if ( !tick || tick % 240 == 0 ) {
			test( 60, true );
			auto [lo, hi] = std::minmax_element( truth.low.begin(), truth.low.end() );
			if ( *hi - *lo > 1.f )
				test( *lo + .35f * ( *hi - *lo ), true );
		}
	}
	void finish() const {
		std::printf( "Reach %u sectors %u affected %u one-sided worst %.7f cm omit %.5f cm\n", columns, hits,
					 separate, worst, exposed );
		verify( columns && hits && separate && exposed > .01f, "Floor coverage not discriminating" );
	}
};
} // namespace orra::reachChecks
