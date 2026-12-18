#include "Engine/Camera/CameraDirector.hpp"
#include <cstdio>

using namespace engine::camera;
int main() {
	CameraDirector director;
	const auto layer = director.addCustomLayer( 1000 );
	if ( !director.isValidLayerHandle( layer ) || director.isValidLayerHandle( kInvalidCameraLayer ) )
		return 2;
	CameraDirector::UpdateInputs input{};
	input.playerPosCm = simd_float3{ 4000000.f, 2000000.f, 1000000.f };
	input.dtSec = 0.f;
	auto pose = CameraPose::lookAt( { 1.125f, 2.375f, 300.25f }, { 90.f, 12.f, 30.f } );
	const auto opening = director.update( input );
	director.setLayerPose( layer, pose, 1.f );
	if ( simd_distance( director.update( input ).positionCm, opening.positionCm ) > .01f )
		return 3;
	director.setLayerPose( layer, pose, 1.f, true );
	const auto after = director.update( input );
	const float distance = simd_distance( after.positionCm, pose.positionCm );
	std::printf( "Zero-time custom cut position error %.8f cm\n", distance );
	if ( distance != 0.f )
		return 1;
	director.setLayerPose( kInvalidCameraLayer, opening, .5f, true );
	if ( simd_distance( director.update( input ).positionCm, pose.positionCm ) != 0.f )
		return 4;
	director.setLayerPose( layer, pose, 0.f, true );
	if ( simd_distance( director.update( input ).positionCm, opening.positionCm ) > .01f )
		return 5;
	director.setLayerPose( layer, pose, 1.f );
	input.dtSec = 1.f / 120.f;
	const auto transition = director.update( input );
	if ( !( simd_distance( transition.positionCm, pose.positionCm ) > .01f &&
			simd_distance( transition.positionCm, opening.positionCm ) > .01f ) )
		return 6;
	return 0;
}
