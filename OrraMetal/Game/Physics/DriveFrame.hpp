#pragma once
#include "Game/Physics/Driven.hpp"
#include "Game/Physics/World.hpp"
#include "Game/Physics/District.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Enemies/ApplauseInjury.hpp"
#include "Game/Enemies/FerryRig.hpp"
#include "Game/Characters/Garments/Sole.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <array>
#include <span>
#include <stdexcept>

namespace orra::physics {
template <size_t Size> struct DrivenSites {
	std::array<Probe, Size> points{};
	unsigned count{};
	void add( Probe p ) {
		if ( count == Size )
			throw std::length_error( "Pose contact surface limit" );
		points[count++] = p;
	}
	std::span<const Probe> span() const { return { points.data(), count }; }
	template <size_t N> void append( const DrivenSites<N>& other ) {
		for ( const auto& p : other.span() )
			add( p );
	}
};

struct BoundFrame {
	using Reply = DrivenSites<1>;
	uint16_t site;
	V3 localCm, halfCm;
	auto measure( const ContactPattern& pattern, DriverAddress address ) const {
		using Result = fx::Result<Reply, DriveFault>;
		Reply answer;
		if ( !pattern.data.capsule )
			return Result::success( answer );
		if ( !site || site > 8191 )
			return Result::failure( DriveFault::Station );
		const float radius = simd_reduce_min( halfCm );
		if ( !( radius > 0 && simd_length_squared( halfCm ) < 1.e10f &&
				simd_length_squared( localCm ) < 1.e14f ) )
			return Result::failure( DriveFault::Invalid );
		if ( radius < .05f || simd_any( simd_abs( localCm.xy ) - halfCm.xy > District::reachCm ) )
			return Result::success( answer );
		const uint64_t base = address.root | 0x8000u | ( unsigned( site ) << 2 );
		// One connected support. All stations share the same rigid
		// velocity, so internal seams must neither admit a particle nor
		// pay a second impulse. Translation alone has no known mass.
		Probe support{ base, localCm, radius, 0, false, address.instance };
		support.halfSpineCm = halfCm.z - radius;
		answer.add( support );
		return Result::success( answer );
	}
};

struct ArticulatedFrame {
	using Reply = DrivenSites<2 * std::tuple_size_v<decltype( applause::Hull::points )>>;
	const Actor& pose;
	V3 origin;
	auto measure( const ContactPattern& pattern, DriverAddress address ) const {
		using Result = fx::Result<Reply, DriveFault>;
		if ( address.instance != pose.instance )
			return Result::failure( DriveFault::Owner );
		if ( pattern.uuid != contactPattern( pose.action ).uuid )
			return Result::failure( DriveFault::Pattern );
		const V3 centre = pose.pos - origin;
		const auto world = [&]( V3 p ) { return centre + applause::local( p, -pose.yaw ); };
		Reply out;
		switch ( sampler( pattern ) ) {
			case Sampler::PairedPalm: {
				const bool second = pose.phase > 1;
				for ( int n = 0; n < 2; ++n ) {
					const auto shape = applause::hull( n, pose.phase - float( second ), second, pose.aim );
					for ( unsigned i = 0; i < shape.points.size(); ++i ) {
						const unsigned part = n * 7 + ( i < 4 ? 0 : 1 + ( i - 4 ) / 7 );
						if ( pose.aim.detached & ( 1u << part ) )
							continue;
						const auto& ball = shape.points[i];
						const bool displaces = i < 4 || ( i - 4 ) % 7 == 6;
						out.add( { address.root | ( uint64_t( n ) << 8 ) | ( i + 1 ), world( ball.at ),
								   ball.radius, applause::anatomy( part ).coupledKg, displaces,
								   address.instance, uint8_t( part ), displaces && address.observePassage } );
					}
				}
				break;
			}
			case Sampler::Waterplane: {
				const auto& d = pattern.data;
				const auto keel = ferryJoints( pose.load, pose.phase ).link[0];
				unsigned i = 0;
				for ( float x : { -d.halfSpanCm, 0.f, d.halfSpanCm } ) {
					const float width = x == 0 ? d.beamCm : d.endBeamCm;
					for ( float y : { -width, width } ) {
						const auto local =
							simd_act( simd_quaternion( keel.rotation ), V3{ x, y, d.keelCm } ) + keel.shift.xyz;
						out.add( { address.root | ++i, world( local ), d.displacementRadiusCm, 0, true,
								   address.instance, UINT8_MAX, address.observePassage } );
					}
				}
				break;
			}
			case Sampler::Bound:
				break;
			default:
				return Result::failure( DriveFault::Pattern );
		}
		return Result::success( out );
	}
};

struct WornFrame {
	struct Reply : DrivenSites<applause::Receipt::capacity + 10> {
		V3 low[2]{};
	};
	const Rig& rig;
	const Receiver& recipient;
	V3 base;
	auto measure( const ContactPattern& pattern, DriverAddress address ) const {
		using Result = fx::Result<Reply, DriveFault>;
		if ( sampler( pattern ) != Sampler::Receiver )
			return Result::failure( DriveFault::Pattern );
		const auto& body = recipient.gloves.body;
		if ( body.start[applause::Receipt::Count] > applause::Receipt::capacity )
			return Result::failure( DriveFault::Invalid );
		Reply out;
		// Keep part-local stations stable through equipment changes.
		static_assert( anatomy::Count < 32 && applause::Receipt::capacity < 255 );
		unsigned used[anatomy::Count]{};
		for ( unsigned i = 0; i < body.start[applause::Receipt::Count]; ++i ) {
			const auto part = body.parts[i];
			if ( part >= anatomy::Count )
				return Result::failure( DriveFault::Station );
			const auto point = body.sites[i];
			out.add( { address.root | ( unsigned( part ) << 8 ) | ++used[part], base + point.xyz, point.w,
					   anatomy::tissue( part ).coupledKg, false, address.instance, uint8_t( part ) } );
		}
		for ( unsigned i = 0; i < 2; ++i ) {
			const auto& cuff = i ? recipient.gloves.far : recipient.gloves.near;
			if ( cuff.present() )
				out.add( { address.root | ( 0x2000 + i ),
						   base + cuff.origin + cuff.axis * pattern.data.mountOffsetCm,
						   i ? pattern.data.farRadiusCm : pattern.data.nearRadiusCm,
						   anatomy::tissue( anatomy::CuffL + i ).coupledKg, false, address.instance,
						   uint8_t( anatomy::CuffL + i ) } );
		}
		for ( int side : { 0, 1 } ) {
			auto& low = out.low[side];
			low.z = std::numeric_limits<float>::max();
			for ( size_t i = 0; i < std::size( boot::tread ); ++i ) {
				const auto& s = boot::tread[i];
				const V4 point = { float( s.x ), side ? s.right : s.left, float( s.z ), 1 };
				const auto p =
					base + applause::local( simd_mul( rig.bones[11 + 3 * side], point ).xyz, -rig.yaw );
				if ( p.z < low.z )
					low = p;
				if ( i != 0 && i != 1 && i != 2 && i != 9 )
					continue;
				const float r = i == 9 ? 2.1f : 3.7f;
				out.add( { address.root | 0x3000u | ( side << 4 ) | i, p + V3{ 0, 0, r }, r,
						   anatomy::tissue( side ? anatomy::FootR : anatomy::FootL ).coupledKg, true,
						   address.instance, uint8_t( side ? anatomy::FootR : anatomy::FootL ),
						   address.observePassage } );
			}
		}
		return Result::success( out );
	}
};

template <class T> inline auto observePose( const Registry& entities, uint32_t id, const T& frame ) {
	return entities.resolve( id ).send( ObservePose<T>{ id } ).run( Context<T>{ entities, frame } );
}

// A small request returns bounded output into one numbered slot. No job
// mutates the registry or simulation. Validate before exposing any result.
struct PoseContacts : DrivenSites<District::dynamicLimit> {
	V3 low[2]{};
	void capture( const Registry& entities, const Rig& rig, const Receiver& recipient, const Cast& cast,
				  const Procession& procession, V3 origin ) {
		const auto player =
			observePose( entities, impact::nell, WornFrame{ rig, recipient, rig.position - origin } );
		if ( !player )
			throw std::logic_error( "Unbound physical wearer" );
		count = 0;
		append( player.value() );
		std::copy_n( player.value().low, 2, low );
		// An afterimage is absent from the pose services.
		for ( const auto& pose : procession.visible ) {
			auto sample = observePose( entities, pose.instance, ArticulatedFrame{ pose, origin } );
			if ( !sample )
				throw std::logic_error( "Unbound articulated pose" );
			append( sample.value() );
		}
		const auto bounds = cast.contactBounds();
		// Chunk only the active dynamic bounds. A large sparse world
		// does not require a sparse array of response slots.
		std::array<BoundFrame::Reply, 32> replies;
		for ( size_t offset = 0; offset < bounds.size(); offset += replies.size() ) {
			const size_t n = std::min( bounds.size() - offset, replies.size() );
			if ( !jobs::parallelFor( n, 8, [&]( size_t index ) {
					 const auto& shape = bounds[offset + index];
					 auto sample =
						 observePose( entities, shape.instance,
									  BoundFrame{ shape.site, shape.centre - origin, shape.halfSize } );
					 if ( !sample )
						 throw std::logic_error( "Unknown physical support" );
					 replies[index] = sample.value();
				 } ) )
				throw std::runtime_error( "Incomplete support sampling" );
			for ( size_t i = 0; i < n; ++i )
				append( replies[i] );
		}
	}
};
} // namespace orra::physics
