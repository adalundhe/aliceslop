#pragma once
#include "Engine/Animation/AnimationRuntime.hpp"
#include <algorithm>
#include <vector>
#include <cmath>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace engine::rigging::frontier {

// Angles are expressed in the frame of the proximal parent. An anchor may
// be a measured joint target or the output of an active muscle constraint.
struct SpineAnchor {
	uint32_t index;
	animation::Quat orientation;
};

class SpineCurve {
	using V3 = core::V3;
	using Q = animation::Quat;
	std::vector<V3> mobility;
	std::vector<uint32_t> chain;
	size_t count = 0;

public:
	static V3 regional( float fraction ) {
		return V3{ .85f + .30f * std::sin( 3.14159265358979323846f * fraction ),
				   fraction < .35f ? 1.25f : fraction < .75f ? .75f : 1.15f,
				   fraction < .30f ? .40f : fraction < .75f ? 1.25f : 1.35f };
	}

	// Different link counts and rest curves are supported. The origin has
	// no length. Subsequent contributions integrate over actual bind chords.
	SpineCurve( const animation::SkeletonData& rest, std::span<const uint32_t> bones,
                std::span<const V3> jointMobility = {} ) {
		if ( !rest.validate() || bones.size() < 2 )
			throw std::invalid_argument( "Invalid spinal arc" );
		count = bones.size();
        if ( !jointMobility.empty() && jointMobility.size() != count - 1 )
            throw std::invalid_argument( "Missing spinal mobility row" );
        mobility.resize( count, V3{} );
		chain.resize( count );
		float length = 0.f;
		std::vector<float> cm( count );
		for ( size_t i = 0; i < count; ++i ) {
			const auto j = bones[i];
			if ( j >= rest.boneCount() || ( i && rest.parentIndex[j] != int32_t( bones[i - 1] ) ) )
				throw std::invalid_argument( "Noncontiguous spine" );
			chain[i] = j;
			if ( i ) {
				cm[i] = simd_length( rest.bindPos[j] );
				if ( !std::isfinite( cm[i] ) || cm[i] <= 0.f )
					throw std::invalid_argument( "Invalid vertebral spacing" );
				length += cm[i];
			}
		}
		float arc = 0.f;
		for ( size_t i = 1; i < count; ++i ) {
            // The recorded weights refer to whole intervals, so multiplying
            // by length here would count each interval twice.
            const V3 increment = jointMobility.empty()
                ? cm[i] * regional( ( arc + .5f * cm[i] ) / length )
                : jointMobility[i - 1];
            mobility[i] = mobility[i - 1] + increment;
            for ( unsigned axis = 0; axis < 3; ++axis )
                if ( !(mobility[i][axis] > mobility[i - 1][axis]) || !std::isfinite(mobility[i][axis]) )
                    throw std::invalid_argument( "Invalid segment rotation share" );
			arc += cm[i];
		}
	}

	// Proportion of bend, flexion and twist delivered by a station.
	V3 share( size_t from, size_t at, size_t to ) const noexcept {
		return ( mobility[at] - mobility[from] ) / ( mobility[to] - mobility[from] );
	}

	Q station( size_t from, size_t at, size_t to, Q a, Q b ) const noexcept {
		using namespace animation;
		if ( at == from )
			return quatNormalize( a );
		if ( at == to )
			return quatNormalize( b );
		const V3 delta = quatToRotVec( quatMul( quatConj( a ), b ) );
		return quatNormalize( quatMul( a, rotVecToQuat( delta * share( from, at, to ) ) ) );
	}

    // The live palette and a sampled anatomical chain consume the same
    // validated station rotations. Callers may provide stack-backed storage.
    template<class Receiver>
    bool sample( std::span<const uint32_t> bones, std::span<const SpineAnchor> anchors,
                 float& maxTwistRad, Receiver&& receive ) const noexcept {
		using namespace animation;
		if ( bones.size() != count || anchors.size() < 2 || anchors.front().index ||
			 anchors.back().index != count - 1 || !std::equal( bones.begin(), bones.end(), chain.begin() ) )
			return false;
		for ( size_t i = 0; i < anchors.size(); ++i ) {
			const auto& a = anchors[i];
			const auto& q = a.orientation;
			const float r = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
			if ( !( r > 1.e-10f ) || !std::isfinite( r ) || ( i && a.index <= anchors[i - 1].index ) )
				return false;
		}
		size_t segment = 1;
		Q parent = Q::identity();
		for ( size_t i = 0; i < count; ++i ) {
			if ( i > anchors[segment].index )
				++segment;
			const auto& a = anchors[segment - 1];
			const auto& b = anchors[segment];
			const Q model = station( a.index, i, b.index, quatNormalize( a.orientation ),
									 quatNormalize( b.orientation ) );
			const Q local = quatNormalize( quatMul( quatConj( parent ), model ) );
            receive( bones[i], model, local );
			if ( i )
				maxTwistRad = std::max( maxTwistRad, std::abs( quatToRotVec( local ).z ) );
			parent = model;
		}
		return true;
	}
	bool solve( std::span<const uint32_t> bones, std::span<const SpineAnchor> anchors,
				animation::PoseBuffer& pose, float& maxTwistRad ) const noexcept {
		for ( auto j : bones )
			if ( j >= pose.boneCount )
				return false;
        return sample( bones, anchors, maxTwistRad, [&]( uint32_t joint, Q, Q local ) noexcept {
            pose.setLocal( joint, pose.localPos( joint ), local, pose.localScale( joint ) );
        } );
    }

};

} // namespace engine::rigging::frontier
