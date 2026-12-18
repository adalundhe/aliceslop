#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Jobs.hpp"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>

namespace engine::physics::rigid {
struct ParallelSolverConfig {
	uint32_t velocityIterations = 10;
	uint32_t largeIslandBodyThreshold = 48;
	uint32_t largeIslandConstraintThreshold = 64;
	uint32_t maxWorkerThreads = 0; // 0 = auto (size each phase using the shared job policy)
	float baumgarteFactor = 0.22f;
	float penetrationSlopCm = 0.05f;
	float restitutionThresholdMps = 0.5f;
	float linearDamping = 0.05f;
	float angularDamping = 0.05f;
	float sleepLinearThresholdMps = 0.04f;
	float sleepAngularThresholdRadS = 0.06f;
	uint16_t sleepTicksRequired = 45;
	bool enableWarmStart = true;
	bool enableSleeping = true;
	bool enableGyroscopic = true;
	bool enableParallel = true;
	bool emitContactEvents = true;
	bool profilePhases = false;
	// Work thresholds are independent of numerical accuracy and lane width.
	uint32_t parallelCollisionBodies = 128u;
	uint32_t parallelCollisionPairs = 256u;
	uint32_t parallelRefitBodies = 64u;
	uint32_t parallelIntegrationBodies = 256u;
	static constexpr uint32_t unionThreshold = 16384u;
	uint32_t parallelUnionContacts = unionThreshold;
	uint32_t parallelCacheContacts = 256u;
	uint32_t islandWorkPerWorker = 16u;
	uint32_t islandFullTeamContacts = 512u;
	// For split projection, separate from the velocity impulse iterations.
	uint32_t positionIterations = 4u;
	uint32_t boundsChunk = 32u;
	uint32_t islandUnionChunk = 512u;

	[[nodiscard]] static engine::core::ConfigResult<ParallelSolverConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ParallelSolverConfig out{};
		out.velocityIterations = r.requireUint( "velocity_iterations", 1u, 128u );
		if ( obj.contains( "bounds_chunk" ) )
			out.boundsChunk = r.requireUintAtLeast( "bounds_chunk", 1u );
		if ( obj.contains( "island_union_chunk" ) )
			out.islandUnionChunk = r.requireUintAtLeast( "island_union_chunk", 1u );
		if ( obj.contains( "position_iterations" ) )
			out.positionIterations = r.requireUint( "position_iterations", 1u, 128u );
		out.largeIslandBodyThreshold = r.requireUint( "large_island_body_threshold", 2u, 65536u );
		out.largeIslandConstraintThreshold = r.requireUint( "large_island_constraint_threshold", 2u, 262144u );
		out.maxWorkerThreads = r.requireUint( "max_worker_threads", 0u, 256u );
		if ( obj.contains( "parallel_collision_bodies" ) )
			out.parallelCollisionBodies = r.requireUintAtLeast( "parallel_collision_bodies", 1u );
		if ( obj.contains( "parallel_collision_pairs" ) )
			out.parallelCollisionPairs = r.requireUintAtLeast( "parallel_collision_pairs", 1u );
		if ( obj.contains( "parallel_refit_bodies" ) )
			out.parallelRefitBodies = r.requireUintAtLeast( "parallel_refit_bodies", 1u );
		if ( obj.contains( "parallel_integration_bodies" ) )
			out.parallelIntegrationBodies = r.requireUintAtLeast( "parallel_integration_bodies", 1u );
		if ( obj.contains( "parallel_union_contacts" ) )
			out.parallelUnionContacts = r.requireUintAtLeast( "parallel_union_contacts", 1u );
		if ( obj.contains( "parallel_cache_contacts" ) )
			out.parallelCacheContacts = r.requireUintAtLeast( "parallel_cache_contacts", 1u );
		if ( obj.contains( "island_work_per_worker" ) )
			out.islandWorkPerWorker = r.requireUintAtLeast( "island_work_per_worker", 1u );
		if ( obj.contains( "island_full_team_contacts" ) )
			out.islandFullTeamContacts = r.requireUintAtLeast( "island_full_team_contacts", 1u );
		out.baumgarteFactor = r.requireFloat( "baumgarte_factor", 0.f, 1.f );
		out.penetrationSlopCm = r.requireFloat( "penetration_slop_cm", 0.f, 10.f );
		out.restitutionThresholdMps = r.requireFloat( "restitution_threshold_mps", 0.f, 100.f );
		out.linearDamping = r.requireFloat( "linear_damping", 0.f, 10.f );
		out.angularDamping = r.requireFloat( "angular_damping", 0.f, 10.f );
		out.sleepLinearThresholdMps = r.requireFloat( "sleep_linear_threshold_mps", 0.f, 10.f );
		out.sleepAngularThresholdRadS = r.requireFloat( "sleep_angular_threshold_rad_s", 0.f, 10.f );
		out.sleepTicksRequired = static_cast<uint16_t>( r.requireUint( "sleep_ticks_required", 1u, 60000u ) );
		out.enableWarmStart = r.requireBool( "enable_warm_start" );
		out.enableSleeping = r.requireBool( "enable_sleeping" );
		out.enableGyroscopic = r.requireBool( "enable_gyroscopic" );
		out.enableParallel = r.requireBool( "enable_parallel" );
		out.emitContactEvents = r.requireBool( "emit_contact_events" );
		out.profilePhases = r.requireBool( "profile_phases" );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<ParallelSolverConfig>( std::move( status ).error() );
		return engine::core::configOk<ParallelSolverConfig>( out );
	}
	[[nodiscard]] static engine::core::ConfigResult<const ParallelSolverConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ParallelSolverConfig>( "Physics/Rigid/ParallelSolver" );
	}
};

// Non-owning row indices for solvers that already know the connected bodies.
// In particular, neither a world anchor nor a sleeping row joins two islands.
struct IslandData {
	uint64_t minBodyId = 0;
	uint32_t bodyBegin = 0, bodyEnd = 0;
	uint32_t contactBegin = 0, contactEnd = 0;
	uint32_t jointBegin = 0, jointEnd = 0;
	bool hasActiveBody = false;
	bool isLarge = false;
};
inline constexpr bool parallelCollisions( const ParallelSolverConfig& cfg, size_t bodies,
										  size_t pairs ) noexcept {
	return cfg.enableParallel &&
		   ( bodies >= cfg.parallelCollisionBodies || pairs >= cfg.parallelCollisionPairs );
}
inline uint32_t solverWorkers( const ParallelSolverConfig& cfg ) noexcept {
	return cfg.enableParallel && cfg.maxWorkerThreads != 1u
			   ? ::engine::jobs::workerCeiling( cfg.maxWorkerThreads )
			   : 1u;
}
inline constexpr uint32_t noIsland = std::numeric_limits<uint32_t>::max();
inline constexpr size_t islandWork( size_t contacts, size_t joints ) noexcept {
	return contacts + 4u * joints;
}
inline constexpr size_t islandWork( const IslandData& island ) noexcept {
	return islandWork( island.contactEnd - island.contactBegin, island.jointEnd - island.jointBegin );
}

inline uint32_t islandTasks( const ParallelSolverConfig& cfg, size_t count, size_t work ) noexcept {
	if ( !count || !work )
		return 0;
	if ( !cfg.enableParallel )
		return 1;
	if ( count < 2 || cfg.maxWorkerThreads == 1 || work / std::max( 1u, cfg.islandWorkPerWorker ) < 2 )
		return 1;
	const auto limit = std::min<size_t>( solverWorkers( cfg ), count );
	return uint32_t( std::max<size_t>( 1, std::min( limit, work / std::max( 1u, cfg.islandWorkPerWorker ) ) ) );
}

// The pool and the game can use the same stable scatter with different storage.
// islandAt must return the same assignment on both passes. Begin becomes
// the provisional write cursor. End bounds each write, even for invalid input.
template <uint32_t IslandData::* Begin, uint32_t IslandData::* End, class GetIsland, class Reserve>
inline uint32_t packIslandRows( std::span<IslandData> islands, uint32_t count, const GetIsland& islandAt,
								const Reserve& reserve ) {
	for ( auto& island : islands )
		island.*End = 0;
	for ( uint32_t i = 0; i < count; ++i ) {
		const uint32_t id = islandAt( i );
		if ( id == noIsland )
			continue;
		if ( id >= islands.size() )
			throw std::out_of_range( "Constraint outside island set" );
		++( islands[id].*End );
	}
	uint32_t length = 0;
	for ( auto& island : islands ) {
		const auto n = island.*End;
		island.*Begin = length;
		length += n;
		island.*End = length;
	}
	const auto rows = reserve( length );
	if ( rows.size() < length )
		throw std::length_error( "Insufficient island row storage" );
	for ( uint32_t i = 0; i < count; ++i ) {
		const uint32_t id = islandAt( i );
		if ( id == noIsland )
			continue;
		if ( id >= islands.size() || islands[id].*Begin >= islands[id].*End )
			throw std::logic_error( "Island assignment changed during scatter" );
		rows[( islands[id].*Begin )++] = i;
	}
	uint32_t start = 0;
	for ( auto& island : islands ) {
		if ( island.*Begin != island.*End )
			throw std::logic_error( "Island row count changed during scatter" );
		island.*Begin = start;
		start = island.*End;
	}
	return length;
}
} // namespace engine::physics::rigid
