#pragma once
#include <stdexcept>

namespace engine::core {
// Synchronous clients can read the immutable process profile without
// constructing the pool. Only the host supplies an explicit profile.
template <class Service, class Settings> const Settings& startupSettings( const Settings* requested ) {
	static const Settings settings = requested ? *requested : Settings{};
	if ( requested && settings != *requested )
		throw std::logic_error( "Process service already configured with different settings" );
	return settings;
}

// Process-wide pools cannot be swapped while tasks retain their addresses.
template <class Service, class Settings> Service& startupService( const Settings* requested ) {
	const auto& settings = startupSettings<Service>( requested );
	static Service service( settings );
	return service;
}
} // namespace engine::core
