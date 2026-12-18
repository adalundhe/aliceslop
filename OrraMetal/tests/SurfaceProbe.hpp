#pragma once
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/City/LiveSurface.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include <memory>

// The production compute kernels, with CPU-visible output for the test.
// Use rig frames, not isolated instances of the expression controls.
namespace orra {
struct SurfaceProbe {
	struct Sample {
		V4 pos, prior, normal;
	};
	static_assert( sizeof( Sample ) == 48 );
	Nell hero;
	std::shared_ptr<EyeStudy> study = std::make_shared<EyeStudy>();
	View view{};
	NeckFrames neck{};
	HandHistory hands{};
	SettingHistory settings{};
	ClothFrames cloth;
	LidHistory lids{};
	LiveSurface surface;
	id<MTLDevice> gpu;
	id<MTLCommandQueue> queue;
	id<MTLBuffer> vertices, take, sites, links, fields;

	SurfaceProbe() : SurfaceProbe( []( const Mesh& ) { return ReliefSet{}; } ) {}
	template <class Fit> explicit SurfaceProbe( Fit fit ) {
		hero.load();
		study->baseline = hero.prepareEyes( study.get() );
		gpu = MTLCreateSystemDefaultDevice();
		queue = [gpu newCommandQueue];
		NSError* issue = nil;
		auto lib =
			[gpu newLibraryWithURL:[NSURL fileURLWithPath:@"Saved/OrraMetal/Glass.metallib"] error:&issue];
		if ( !queue || !lib )
			throw std::runtime_error( issue ? issue.localizedDescription.UTF8String : "No Metal queue" );
		auto copy = [&]( const auto& array ) {
			auto result = [gpu newBufferWithBytes:array.data()
										   length:array.size() * sizeof( array.front() )
										  options:MTLResourceStorageModeShared];
			if ( !result )
				throw std::runtime_error( "Cannot upload character for surface checks" );
			return result;
		};
		vertices = copy( hero.mesh.vertices );
		take = copy( hero.samples );
		sites = copy( hero.neck );
		links = copy( hero.faceMap );
		fields = copy( hero.fields );
		auto registry = ::game::orra::runtime::projectRegistry();
		const auto* config = ::engine::core::requireConfigOrThrow(
			::engine::streaming::ShaderStreamerConfig::loadDefaultConfig( *registry ) );
		::game::orra::runtime::MetalPipelines programs( gpu, lib, *config );
		surface.setup( gpu, programs, hero, true, fit( hero.mesh ) );
	}
	std::shared_ptr<const combat::ReceivingSkin> contactSkin;
	void attachContact( Rig& rig ) {
		if ( !contactSkin )
			contactSkin = bindReceivingSkin( hero, take, fields );
		rig.attachSurfaces( contactSkin );
	}
	void update( const Rig& rig, unsigned tick, bool cut ) {
		view.prev = view.now;
		lids.previous = lids.now;
		neck.prev = neck.now;
		auto& p = view.now;
		hands.previous = cut ? rig.hands : hands.now;
		hands.now = rig.hands;
		settings.update( rig.settings, cut );
		cloth.update( rig.clothField(), cut );
		p.model = matrix_identity_float4x4;
		std::copy_n( rig.bones, 18, p.bones );
		std::copy_n( rig.muscles, 28, p.muscle );
		p.frame = { listeningKey( tick ), float( hero.stride ), rig.breath, rig.flush };
		p.stress = rig.face.stress;
		auto& n = neck.now;
		n = Nell::Cervical( p.frame.x, rig.yokeWeight );
		n.face = rig.face;
		n.collar = rig.neckline;
		n.carried = rig.carried;
		std::copy_n( rig.transport, 4, n.transport );
		std::copy_n( rig.skirt, 48, n.skirt );
		lids.now = lidSupport( rig.eyes );
		if ( cut ) {
			view.prev = view.now;
			neck.prev = neck.now;
			lids.previous = lids.now;
		}
	}
	const Sample* read( bool omit = false ) const {
		@autoreleasepool {
			auto c = [queue commandBuffer];
			LidHistory edge = omit ? LidHistory{} : lids;
			surface.encode( c, view, neck, edge, vertices, take, sites, links, fields, settings, hands, cloth );
			[c commit];
			[c waitUntilCompleted];
			if ( c.status != MTLCommandBufferStatusCompleted )
				throw std::runtime_error( c.error ? c.error.localizedDescription.UTF8String
												  : "Incomplete Metal submission" );
			return static_cast<const Sample*>( surface.solved.contents );
		}
	}
};
} // namespace orra
