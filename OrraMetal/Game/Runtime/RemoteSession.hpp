#pragma once
#include "Engine/Remote/Values.hpp"
#include "Engine/Telemetry/Profiler.hpp"
#include "Game/Runtime/FrameStats.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include <algorithm>
#include <cstdlib>

namespace game::orra::runtime::session {
using ::engine::remote::Json;
using ::engine::remote::rounded;

// The launch owns its settings. Inspection must neither reload the registry
// nor substitute values from another session.
[[nodiscard]] inline Json configStatus( const ::engine::core::ConfigRegistry& registry, const Json& params ) {
	Json loaded = Json::array();
	if ( params.has( "keys" ) ) {
		for ( const Json& key : params.at( "keys" ).items() )
			if ( registry.contains( key.string() ) )
				loaded.push( key.string() );
	}
	Json presets = Json::array();
	if ( auto layers = registry.presetLayers() )
		for ( const auto& layer : *layers )
			presets.push( layer.id );
	const char* named = std::getenv( "ORRA_CONFIG_OVERRIDES" );
	Json registered = Json::array();
	for ( const std::filesystem::path& directory : registry.overrideSearchRoots() )
		registered.push( directory.string() );
	return Json::object()
		.set( "configs", registry.size() )
		.set( "generation", registry.generation() )
		.set( "loaded", std::move( loaded ) )
		.set( "presets", std::move( presets ) )
		.set( "projectOverrides", projectOverrides )
		.set( "overrideEnvironment", named ? named : "" )
		.set( "overrideRoots", std::move( registered ) )
		.set( "reloadable", false )
		.set( "requiresRelaunch", true );
}

[[nodiscard]] inline Json profileScopes( const ::engine::telemetry::Profiler& profiler, size_t limit ) {
	const auto scopes = profiler.computeScopeStats();
	const auto kept = std::min( scopes.size(), limit );
	constexpr double msPerNs = 1.e-6;
	Json list = Json::array();
	for ( size_t i = 0; i < kept; ++i ) {
		const ::engine::telemetry::ScopeStats& scope = scopes[i];
		list.push( Json::object()
					   .set( "name", scope.name )
					   .set( "calls", scope.callCount )
					   .set( "meanMs", rounded( scope.meanNs * msPerNs ) )
					   .set( "medianMs", rounded( scope.p50Ns * msPerNs ) )
					   .set( "p95Ms", rounded( scope.p95Ns * msPerNs ) )
					   .set( "p99Ms", rounded( scope.p99Ns * msPerNs ) )
					   .set( "peakMs", rounded( scope.maxNs * msPerNs ) )
					   .set( "totalMs", rounded( scope.totalNs * msPerNs, 1000. ) ) );
	}
	return Json::object()
		.set( "total", scopes.size() )
		.set( "omitted", scopes.size() - kept )
		.set( "scopes", std::move( list ) );
}

[[nodiscard]] inline Json submissionCosts( const FrameStats::Commands& commands ) {
	using Work = FrameStats::Commands;
	const auto cost = [&]( Work::Kind kind ) {
		const auto& part = commands.parts[kind];
		return Json::object().set( "count", part.count ).set( "sumMs", rounded( part.ms, 1000. ) );
	};
	return Json::object()
		.set( "count", commands.count() )
		.set( "sumMs", rounded( commands.totalMs(), 1000. ) )
		.set( "invalid", commands.invalid )
		.set( "failed", commands.errors )
		.set( "render", cost( Work::Render ) )
		.set( "stream", cost( Work::Stream ) )
		.set( "readback", cost( Work::Readback ) )
		.set( "upload", cost( Work::Upload ) );
}

[[nodiscard]] inline Json framePacing( const FrameStats::Summary& totals ) {
	const auto& profile = totals.motion.profile;
	const auto tail = []( const auto& each ) {
		return Json::object()
			.set( "windowSamples", each.window )
			.set( "p999Ms", rounded( each.p999Ms, 1000. ) )
			.set( "worstFrame", each.worst.frame )
			.set( "worstTick", each.worst.tick );
	};
	return Json::object()
		.set( "completed", totals.completed )
		.set( "failed", totals.failed )
		.set( "pendingDisplay", totals.pendingDisplay )
		.set( "pendingGpu", totals.pendingGpu )
		.set( "invalidStamp", totals.invalidStamp )
		.set( "invalidGpu", totals.invalidGpu )
		.set( "nonmonotonic", totals.nonmonotonic )
		.set( "reordered", totals.reordered )
		.set( "expired", totals.expired )
		.set( "late", totals.late )
		.set( "recovered", totals.recovered )
		.set( "resumes", totals.resumes )
		.set( "lastPresentedFrame", totals.lastPresented.frame )
		.set( "lastPresentedTick", totals.lastPresented.tick )
		.set( "display", tail( totals.display ) )
		.set( "gpu", tail( totals.gpu ) )
		.set( "motion", Json::object()
							.set( "firstTick", totals.motion.firstTick )
							.set( "repeats", totals.motion.repeats )
							.set( "regressions", totals.motion.regressions )
							.set( "maxStepTicks", totals.motion.maxStepTicks )
							.set( "maxHoldMs", rounded( totals.motion.maxHoldMs, 1000. ) )
							.set( "maxDriftMs", rounded( totals.motion.maxDriftMs, 1000. ) )
							.set( "continuous", totals.motion.continuous() ) )
		.set( "targetFps", profile.targetFps )
		.set( "floorFps", profile.floorFps )
		.set( "historyCapacity", profile.historyCapacity )
		.set( "submissions", submissionCosts( totals.commands ) );
}
} // namespace game::orra::runtime::session
