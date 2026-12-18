#pragma once
#include "Engine/Core/Config.hpp"
#include "Game/Characters/Nell/AxialSurface.h"
#include "Game/Characters/Garments/ClothSurface.h"
#include "Game/Characters/Garments/Dress.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Garments/ArmVolumes.hpp"
#include "Game/Characters/Garments/StockFit.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <string_view>

namespace game::orra::characters::garments {

struct DressMotionConfig {
	float elbowArcMinCm = -12.f;
	float elbowArcMaxCm = 13.f;
	float elbowArcBlendBand = 0.15f;
	float sleeveCapZMinCm = 127.f;
	float sleeveCapZMaxCm = 139.f;
	float sleeveSeamGain = 0.36f;
	float skirtFloorClearanceCm = 0.85f;
	float strainClampLimit = 0.45f;
	float bodiceEaseZMinCm = 91.f;
	float bodiceEaseZMaxCm = 117.f;
	float sleeveYokeZMinCm = 115.f;
	float sleeveYokeZMaxCm = 123.f;

	[[nodiscard]] static constexpr DressMotionConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<DressMotionConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		DressMotionConfig cfg{};
		cfg.elbowArcMinCm = r.requireFloat( "elbow_arc_min_cm", -100.f, 100.f );
		cfg.elbowArcMaxCm = r.requireFloat( "elbow_arc_max_cm", -100.f, 100.f );
		cfg.elbowArcBlendBand = r.requireFloat( "elbow_arc_blend_band", 0.01f, 0.49f );
		cfg.sleeveCapZMinCm = r.requireFloat( "sleeve_cap_z_min_cm", 50.f, 200.f );
		cfg.sleeveCapZMaxCm = r.requireFloat( "sleeve_cap_z_max_cm", 50.f, 200.f );
		cfg.sleeveSeamGain = r.requireFloat( "sleeve_seam_gain", 0.f, 1.f );
		cfg.skirtFloorClearanceCm = r.requireFloat( "skirt_floor_clearance_cm", 0.f, 20.f );
		cfg.strainClampLimit = r.requireFloat( "strain_clamp_limit", 0.01f, 2.f );
		cfg.bodiceEaseZMinCm = r.requireFloat( "bodice_ease_z_min_cm", 50.f, 200.f );
		cfg.bodiceEaseZMaxCm = r.requireFloat( "bodice_ease_z_max_cm", 50.f, 200.f );
		cfg.sleeveYokeZMinCm = r.requireFloat( "sleeve_yoke_z_min_cm", 50.f, 200.f );
		cfg.sleeveYokeZMaxCm = r.requireFloat( "sleeve_yoke_z_max_cm", 50.f, 200.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<DressMotionConfig>( std::move( status ).error() );
		return ::engine::core::configOk<DressMotionConfig>( cfg );
	}
};

} // namespace game::orra::characters::garments

namespace orra {
struct DressMotion {
	std::shared_ptr<const DressStudy> study;
	weave::Loom fabric;
	weave::LayerState layerState;
	weave::FoldState foldState;
	weave::ContactState contact;
	std::vector<weave::Support> frame;
	std::vector<V4> history;
	static float ramp( float a, float b, float x ) {
		float t = std::clamp( ( x - a ) / ( b - a ), 0.f, 1.f );
		return t * t * ( 3.f - 2.f * t );
	}
	static M4 blend( M4 a, M4 b, float t ) {
		M4 out;
		for ( int i = 0; i < 4; ++i )
			out.columns[i] = a.columns[i] + t * ( b.columns[i] - a.columns[i] );
		return out;
	}
	static V3 sample( M4 a, V3 p ) { return simd_mul( a, simd_make_float4( p, 1.f ) ).xyz; }
	static M4 shoulder( const Rig& r, float sign ) {
		auto a = r.bones[1];
		const V3 socket = AxialSurface::armRoot( sign );
		a.columns[3].xyz += sample( r.bones[sign < 0 ? 3 : 6], socket ) - sample( a, socket );
		return a;
	}
	// The sleeve spans a bent joint, so blend a continuous turn
	// about the shared elbow. Blending the translated end points
	// directly can collapse the inside fold through the outside wall.
	static M4 elbowArc( M4 fore, M4 upper, V3 elbow, V3 p, float side ) {
		V3 axis = simd_normalize( V3{ -.22f, -.21f * side, .955f } );
		float h = simd_dot( p - elbow, axis );
		if ( h <= -12.f )
			return fore;
		if ( h >= 13.f )
			return upper;
		float u = ( h + 12.f ) * .04f;
		constexpr float f = .15f;
		float t = ( u < f		  ? u * u / ( 2.f * f )
					: u > 1.f - f ? 1.f - f - ( 1.f - u ) * ( 1.f - u ) / ( 2.f * f )
								  : u - .5f * f ) /
				  ( 1.f - f );
		auto qa = simd_quaternion( fore ), qb = simd_quaternion( upper );
		auto q = simd_slerp( qa, qb, t );
		auto result = simd_matrix4x4( q );
		V3 centre = sample( fore, elbow );
		result.columns[3] = simd_make_float4( centre - sample( result, elbow ), 1.f );
		return result;
	}
	static M4 carrier( const Rig& r, int part, V3 p ) {
		auto& b = r.bones;
		float z = p.z;
		if ( part == 7 )
			return b[0];
		if ( part == 3 )
			return AxialSurface::frame( b, p );
		if ( part == 5 || part == 6 ) {
			int i = part == 5 ? 9 : 12;
			return blend( blend( b[i + 2], b[i + 1], ramp( 8, 17, z ) ), blend( b[i], b[0], ramp( 69, 86, z ) ),
						  ramp( 40, 51, z ) );
		}
		int i = part == 1 ? 3 : 6;
		float side = part == 1 ? -1.f : 1.f;
		V3 wrist{ 8.015f, 26.673f * side, 88.668f }, elbow = AxialSurface::armBend( side );
		float fore = simd_dot( p - wrist, simd_normalize( elbow - wrist ) );
		auto arm = blend( b[i + 2], elbowArc( b[i + 1], b[i], elbow, p, side ), ramp( -2, 3, fore ) );
		float cap = ramp( 127, 139, z ) * ( 1.f - .6f * ramp( 14, 22, std::abs( p.y ) ) );
		float seam = .36f * ( 1.f - ramp( 8, 14, std::abs( p.y ) ) );
		if ( z <= 127 )
			return arm;
		auto fitted = blend( arm, blend( shoulder( r, side ), b[1], seam ), cap );
		return SleeveArc::carry( fitted, arm, b[1], b[i], b[1], side, z );
	}
	void attach( const Rig& r, std::shared_ptr<const DressStudy> pattern, unsigned tick ) {
		if ( !pattern || pattern->pins.empty() || pattern->panel.guide.size() != pattern->track.size() )
			throw std::invalid_argument( "Missing garment simulation network" );
		study = std::move( pattern );
		fabric.prepare( study->panel );
		layerState.prepare( study->layers, fabric.mark.size() );
		foldState.prepare( study->fold, study->contact.back );
		contact.prepare( fabric.mark.size() );
		frame.resize( fabric.mark.size() );
		history.assign( frame.size(), V4{} );
		step( r, tick, true );
	}
	void step( const Rig& r, unsigned tick, bool reset ) {
		if ( !study )
			return; // Pure support tests can run without a loaded costume.
		auto yaw = simd_quaternion( r.yaw, V3{ 0, 0, 1 } );
		const float key = listeningKey( tick );
		for ( unsigned i = 0; i < frame.size(); ++i ) {
			const auto& guide = study->panel.guide[i];
			const auto p = guide.restCm;
			const int part = guide.part;
			M4 m = carrier( r, part, p );
			V3 localNormal = guide.normal, bind = part == 3 ? AxialSurface::local( p, r.muscles, r.breath ) : p;
			if ( part == 7 ) {
				const auto surface = clothSurface( r.skirt, p );
				bind = surface.cm;
				localNormal = surface.carry( localNormal );
			}
			auto base = sample( m, bind );
			if ( study->track[i] >= 0 ) {
				const V3 motion = study->sample[study->track[i]].at( key );
				const float ease = part == 3 ? ramp( 91, 117, p.z ) : .6f * ramp( 127, 139, p.z );
				auto matrix = blend( r.transport[part == 3 ? 0 : part + 1], r.transport[1], ease );
				if ( part != 3 && p.z > 127.f )
					matrix =
						SleeveArc::carry( matrix, r.transport[part + 1], r.transport[1],
										  r.bones[part == 1 ? 3 : 6], r.bones[1], part == 1 ? -1.f : 1.f, p.z );
				auto rest = sample( matrix, p + motion );
				base += r.yokeWeight * ( part == 3 ? 1.f : ramp( 115, 123, p.z ) ) * ( rest - base );
			}
			V3 axis = simd_mul( m, simd_make_float4( localNormal, 0.f ) ).xyz;
			V3 normal = simd_length_squared( axis ) > .0001f ? simd_normalize( axis ) : guide.normal;
			frame[i] = { simd_act( yaw, base ), simd_act( yaw, normal ) };
		}
		// Relative air and wet mass share the simulation sample used by
		// the coarse skirt, groom, skin and exertion budget.
		layerState.begin( fabric.mark );
		fabric.solve( study->panel, frame, r.position, r.surface().local.windMps, SimulationTick, reset,
					  r.clothWater() );
		const float floorCm = r.supportZ() - r.position.z + .85f;
		auto q = simd_conjugate( yaw );
		for ( size_t k = 0; k < frame.size(); ++k ) {
			auto& m = fabric.mark[k];
			V3 d = simd_act( q, m.displacement ) * 100.f;
			if ( study->panel.guide[k].part == 7 )
				d.z = std::max( d.z, -std::max( .0f, frame[k].cm.z - floorCm ) );
			history[k] = simd_make_float4( d, 0.f );
		}
		// This step already has the final wrist, finger, mount and
		// knee poses. Project through the same panel chart as the
		// draw. Preserve the layer and reverse-side limits afterwards.
		if ( !study->stock )
			throw std::logic_error( "Missing lower-body surface" );
		const StockFit::Surface stock( *study->stock, r, history );
		contact.project( *study, r.skirt, r.bones[0], frame, floorCm, history, fabric.mark,
						 armvolume::sample( r ), stock );
		layerState.project(
			study->layers, study->panel.guide, [&]( V3 p ) { return clothSurface( r.skirt, p ); }, r.bones[0],
			history );
		contact.finish( layerState.changed );
		foldState.project(
			study->fold, study->panel.guide, [&]( V3 p ) { return clothSurface( r.skirt, p ); }, r.bones[0],
			frame, floorCm, history, layerState.changed );
		layerState.commit( fabric.mark, frame, history, yaw, reset, SimulationTick );
		fabric.measureStrain( study->panel, [&]( unsigned i ) {
			// A floor clamp can also shorten a span. World Z and the
			// transmitted local Z agree under the actor's yaw.
			auto point = fabric.mark[i].point;
			point.z = .01f * ( frame[i].cm.z + history[i].z );
			return point;
		} );
		for ( size_t i = 0; i < history.size(); ++i ) {
			auto& m = fabric.mark[i];
			m.loaded = weave::Loom::pressed( study->panel.guide[i], m, frame[i].normal, contact.changed[i] );
			history[i].w = std::clamp( m.strain, -.45f, .45f );
		}
	}
	V3 offset( int part, int material, V3 p ) const {
		if ( !study )
			throw std::logic_error( "Cloth query before study attachment" );
		auto tag = material;
		// Hardware contacts use the exterior patch at their own latch.
		// Lower returns and applique stitches have separate explicit pins.
		if ( part == 7 )
			tag = material == 4 ? 1028 : material == 3 ? 771 : 514;
		if ( part == 1 || part == 2 )
			tag = ( p.z < 105 ? 2304 : 2048 ) + material;
		auto type = DressStudy::piece( part, uint16_t( tag ) );
		if ( type == DressStudy::Cuts )
			throw std::invalid_argument( "No cloth at that attachment" );
		return study->pin( type, p, 0 ).read( history ).xyz;
	}
	void visit( const auto& add ) const {
		add( fabric.initialized );
		if ( !fabric.initialized )
			return;
		auto v = [&]( V3 a ) {
			add( a.x );
			add( a.y );
			add( a.z );
		};
		v( fabric.origin );
		for ( const auto& m : fabric.mark ) {
			v( m.displacement );
			v( m.speed );
			v( m.baseSpeed );
			v( m.priorCm );
			add( m.strain );
			add( m.tensionN );
			add( m.loaded );
		}
	}
};
} // namespace orra
