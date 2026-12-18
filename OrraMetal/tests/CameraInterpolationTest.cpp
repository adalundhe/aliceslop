#include "Engine/Core/SimulationTime.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Lighting/SceneCamera.hpp"
#include <cstdio>

// The engine can reset optical velocity between two sub-frame samples.
// The scene owns discontinuities that discard both old endpoints.
int main() {
	using namespace game::orra::lighting;
	auto config = game::orra::runtime::projectRegistry();
	SceneCamera camera( *config );
	const auto distance = camera.marks().travelBoom;
	auto push = [&]( float pan, unsigned tick, bool cut ) {
		const simd_float3 target{ 0.f, pan, 93.f };
		ShotMark mark{ target - simd_float3{ distance, 0, 0 }, target, camera.marks().travelMm, 1.f, distance };
		camera.locate( mark, tick, 1.f / engine::core::SimulationHz, cut, 1.f );
	};
	push( -45.f, 0, true );
	push( 300.f, 1, false );
	auto display = [&]( float alpha, bool cut ) {
		camera.setPresentationAlpha( alpha, 1.f / 60, cut );
		return camera.expose( 1920, 1080, { 0, 0 } ).eyeCm.y;
	};
	const float middle = display( .5f, false );
	const float cut = display( .25f, true );
	const float held = display( .5f, false );
	push( 308.f, 2, false );
	const float resumed = display( .25f, false );
	std::printf( "Pan centre %.6f, reset %.6f, redraw %.6f, resumed %.6f cm\n", middle, cut, held, resumed );
	return middle == 127.5f && cut == 300.f && held == 300.f && resumed == 302.f ? 0 : 1;
}
