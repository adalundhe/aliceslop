#pragma once

// Finding a way for bodies of different sizes through the same place.

#include "Bench.hpp"
#include "Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp"

#include <memory>

namespace orra::bench {

class RoutesLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return { "routes", "Routes by size",
				 "the route planner that knows how wide every gap is: one courtyard, crossed by bodies of "
				 "different sizes.",
				 "OrraMetal/Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.number( "radiusCm", radius_, 4., 250., "Half the width of the body to find a way for." );
		knobs.number( "culvertCm", culvert_, 10., 200., "How wide the drain in the middle of the wall is." );
		knobs.number( "alleyCm", alley_, 10., 300., "How wide the alley is." );
		knobs.number( "avenueCm", avenue_, 50., 400., "How wide the avenue at the far end is." );
		knobs.number( "startM", startY_, 1., 15., "Where the body starts, across the courtyard." );
		knobs.number( "goalM", goalY_, 1., 15., "Where it is going, across the courtyard." );
	}

	void changed() override {
		namespace nav = ::engine::navigation::frontier;
		problem_.clear();
		routes_.clear();
		walls_.clear();
		const float a = float( alley_ ) / 200.f, c = float( culvert_ ) / 200.f, w = float( avenue_ ) / 100.f;
		// One wall from south to north, with the alley centred at 4 m, the drain at 8 m and the avenue against
		// the north side.
		const auto wall = [this]( float from, float to ) {
			if ( to - from > .02f )
				walls_.push_back( { simd_float3{ 7.5f, from, 0.f }, simd_float3{ 8.5f, to, 3.5f } } );
		};
		wall( 0.f, 4.f - a );
		wall( 4.f + a, 8.f - c );
		wall( 8.f + c, 16.f - w );
		walls_.push_back( { simd_float3{ 0.f, 16.f, 0.f }, simd_float3{ 16.f, 16.5f, 3.5f } } );
		walls_.push_back( { simd_float3{ 0.f, -.5f, 0.f }, simd_float3{ 16.f, 0.f, 3.5f } } );

		nav::MultiRadiusHpaNav plan( nav::MultiRadiusHpaNavConfig{} );
		if ( !plan.initialize( 1u, 1u, 16.f, 1u, 0.f, 0.f, 0.f ) ) {
			problem_ = "The planner refused the courtyard.";
			return;
		}
		std::vector<nav::ArchitectureBox> solid;
		for ( const auto& [low, high] : walls_ )
			solid.push_back( nav::ArchitectureBox{ low, high } );
		if ( !plan.streamInTile( 0, 0, solid ) ) {
			problem_ = "The planner could not build the courtyard.";
			return;
		}
		nav::MultiRadiusQueryContext room;
		room.prepare( plan.maxPolySlots(), plan.hpaNodeCount(), 512u );
		struct Size {
			const char* name;
			double radiusCm;
		};
		for ( const Size& size : { Size{ "This body", radius_ }, Size{ "Rat", 8. }, Size{ "Person", 30. },
								   Size{ "Knight", 55. }, Size{ "Giant", 150. } } ) {
			nav::MultiRadiusQueryFilter body;
			body.agentRadiusCm = uint16_t( std::lround( size.radiusCm ) );
			body.forceDetailedOnly = true;
			// The planner allocates nothing, so the caller gives the route its room.
			nav::FrontierPath path;
			path.waypoints.reserve( 256 );
			const auto answer = plan.findPath( { 2.5f, float( startY_ ), 0.f }, { 13.5f, float( goalY_ ), 0.f },
											   body, room, path );
			Route route;
			route.name = size.name;
			route.radiusCm = size.radiusCm;
			route.found = bool( answer ) && path.found;
			route.costM = path.totalCostM;
			route.looked = path.nodesExpanded;
			if ( !answer )
				route.why = answer.error() == nav::FrontierNavError::PathNotFound ? "no gap is wide enough"
							: answer.error() == nav::FrontierNavError::StartNotNavigable
								? "no room where it starts"
							: answer.error() == nav::FrontierNavError::GoalNotNavigable
								? "no room where it is going"
								: "the planner could not answer";
			if ( route.found )
				for ( const nav::FrontierWaypoint& at : path.waypoints )
					route.points.push_back( { at.posM.x, at.posM.y } );
			routes_.push_back( std::move( route ) );
		}
	}

	void results( Json& out ) const override {
		Figure plan( "m" );
		plan.box( "ground", { 0., 0. }, { 16., 16. } );
		for ( const auto& [low, high] : walls_ )
			plan.box( "solid", { low.x, low.y }, { high.x, high.y } );
		static constexpr std::array tones{ "first", "second", "third", "fourth", "fifth" };
		Json list = Json::array();
		for ( size_t i = routes_.size(); i-- > 0; )
			if ( routes_[i].found )
				plan.line( tones[i], routes_[i].points, routes_[i].name );
		plan.dot( "quiet", { 2.5, startY_ }, "Start" ).dot( "quiet", { 13.5, goalY_ }, "Goal" );
		for ( const Route& route : routes_ )
			list.push( Json::object()
						   .set( "name", route.name )
						   .set( "radiusCm", rounded( route.radiusCm, 10. ) )
						   .set( "found", route.found )
						   .set( "why", route.why.empty() ? Json() : Json( route.why ) )
						   .set( "lengthM", route.found ? rounded( route.costM, 100. ) : Json() )
						   .set( "turns", route.points.size() > 2 ? route.points.size() - 2 : 0 )
						   .set( "searched", route.looked ) );
		out.set( "problem", problem_.empty() ? Json() : Json( problem_ ) )
			.set( "routes", std::move( list ) )
			.set( "figure", std::move( plan ).json() );
	}

private:
	struct Route {
		std::string name, why;
		double radiusCm = 0.;
		bool found = false;
		double costM = 0.;
		uint32_t looked = 0;
		std::vector<Point> points;
	};
	double radius_ = 30., culvert_ = 30., alley_ = 120., avenue_ = 400., startY_ = 8., goalY_ = 8.;
	std::vector<std::pair<simd_float3, simd_float3>> walls_;
	std::vector<Route> routes_;
	std::string problem_;
};

} // namespace orra::bench
