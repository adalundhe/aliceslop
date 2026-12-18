#include "Game/Runtime/ProjectConfig.hpp"
#include "Engine/Core/Jobs.hpp"
#include <atomic>
#include <cassert>
#include <cstdio>

int main() {
	auto registry = game::orra::runtime::projectRegistry();
	registry->setEngineOverrideJson( "Core/AllCoreRuntime", R"({"max_team_threads":2,"barrier_spin_us":7})" );
	registry->setEngineOverrideJson( "Core/Jobs", R"({"default_thread_count":1})" );
	using namespace engine::core;
	auto profile = *requireConfigOrThrow( AllCoreRuntimeConfig::loadDefaultConfig( *registry ) );
	const auto& jobs = *requireConfigOrThrow( engine::jobs::JobsConfig::loadDefaultConfig( *registry ) );
	const auto& shared = startupSettings<engine::jobs::Scheduler>( &jobs );
	assert( shared == jobs );
	auto& team = allCoreTeam( &profile );
	auto& scheduler = engine::jobs::globalScheduler( &jobs );
	assert( &team == &allCoreTeam() && &team == &allCoreTeam( &profile ) );
	assert( team.maxThreads() == std::min( 2u, cpuTopology().totalCores ) );
	assert( team.barrierSpinUsValue() == 7 );
	assert( &scheduler == &engine::jobs::globalScheduler() && scheduler.threadCount() == 1 );
	std::atomic_uint calls{};
	allCoreTeam().run( 8, [&]( uint32_t, uint32_t ) { ++calls; } );
	assert( calls == team.maxThreads() );
	auto pending = scheduler.submitIO( [&] { ++calls; } );
	scheduler.wait( pending );
	assert( calls == team.maxThreads() + 1 );
	++profile.barrierSpinUs;
	try {
		(void)allCoreTeam( &profile );
		assert( false );
	} catch ( const std::logic_error& ) {
	}
	assert( team.barrierSpinUsValue() == 7 );
	std::printf( "Configured global team %u, I/O scheduler %zu, late conflicting init rejected\n",
				 team.maxThreads(), scheduler.threadCount() );
}
