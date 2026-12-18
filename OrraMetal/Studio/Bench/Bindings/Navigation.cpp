// Navigation: finding the way.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Navigation/DynamicNavMesh.hpp"

using namespace engine::navigation;
namespace fx = engine::fx;

namespace {

// The engine's own test: a wall across the way, and a place to vault it.
struct Route {
	simd_float3 startM{ 8.f, 24.f, 0.f }, goalM{ 36.f, 24.f, 0.f };
	NavObstacleBox wall{ { 20.f, 8.f, 0.f }, { 22.f, 44.f, 3.f } };
	OffMeshLinkKind link = OffMeshLinkKind::Vault;
	simd_float3 linkStartM{ 18.5f, 24.f, 0.f }, linkEndM{ 23.5f, 24.f, 0.f };
	float costMultiplier = 1.15f, requiredClearanceM = 1.85f;
};

const orra::bench::Bound navigation{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Navigation/DynamicNavMesh.hpp", "A* and funnel path with off-mesh links" )
		.config<DynamicNavMeshConfig>()
		.input<Route>()
		.input<NavQueryFilter>( "filter" )
		.limit( "filter.agentClearanceM", .5, 3. )
		.make( []( const DynamicNavMeshConfig& config, const Route& in ) {
			using World = fx::Result<NavMeshWorld, NavError>;
			NavMeshWorld world( config );
			if ( const auto ready = world.initializeFromConfig(); !ready )
				return World::failure( ready.error() );
			world.buildAllTiles( std::span( &in.wall, 1 ) );
			if ( in.link != OffMeshLinkKind::None ) {
				if ( const auto link = world.addOffMeshLink( in.link, in.linkStartM, in.linkEndM, true,
															 in.costMultiplier, in.requiredClearanceM );
					 !link )
					return World::failure( link.error() );
			}
			return World::success( std::move( world ) );
		} )
		.answer( []( const NavMeshWorld& world, const Route& in, const NavQueryFilter& filter ) {
			NavQueryContext context;
			context.prepare( world.maxPolySlots(), 512u );
			NavPath path;
			const auto found = world.findPath( in.startM, in.goalM, context, path, filter );
			using Path = fx::Result<NavPath, NavError>;
			return found ? Path::success( std::move( path ) ) : Path::failure( found.error() );
		} )
		.sweep( "filter.agentClearanceM", 1., 2.6 );
} };

} // namespace
