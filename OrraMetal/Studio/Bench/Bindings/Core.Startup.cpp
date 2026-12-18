// Core: what a process settles once and keeps.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Core/StartupService.hpp"

namespace {

// Two pools that are never made: only their settings are asked for, and they are this file's own, so that no real
// service of the engine is settled by a page. The engine keeps one profile for each kind of service, so each of the
// two stands for a process in which a different caller came first.
struct PoolWhoseHostCameFirst;
struct PoolWhoseClientCameFirst;

// What a client is given when it reads before any host has installed a profile: the type's own defaults.
struct Profile {
	uint32_t maxTeamThreads = 0, barrierSpinUs = 0;
	bool operator==( const Profile& ) const = default;
};

enum class First { Host, Client };

// Who asked first in the process, and who asks now. A host supplies a profile, the engine test's two threads and
// seven microseconds to start with; a client supplies none and reads what is there.
struct Late {
	First first = First::Host;
	bool suppliesProfile = true;
	uint32_t maxTeamThreads = 2, barrierSpinUs = 7;
};

template <class Pool> const Profile& asked( const Late& in, bool hostFirst ) {
	static const Profile host{ 2, 7 };
	(void)engine::core::startupSettings<Pool>( hostFirst ? &host : nullptr );
	const Profile now{ in.maxTeamThreads, in.barrierSpinUs };
	return engine::core::startupSettings<Pool, Profile>( in.suppliesProfile ? &now : nullptr );
}

const orra::bench::Bound startup{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Core/StartupService.hpp", "Process profile installed once and late conflicting requests" )
		.input<Late>()
		.limit( "maxTeamThreads", 1, 64 )
		.limit( "barrierSpinUs", 0, 1000 )
		.answer( "installed", []( const Late& in ) {
			return in.first == First::Host ? asked<PoolWhoseHostCameFirst>( in, true )
										   : asked<PoolWhoseClientCameFirst>( in, false );
		} );
} };

} // namespace
