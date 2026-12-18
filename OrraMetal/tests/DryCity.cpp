// Explicit dry stage for the small solver fixtures that provide their
// own planes and stairs. WeatherTest and ExchangeTest link City.cpp.
#include "Game/City/City.hpp"

orra::weather::Climate orra::City::climate( V3, bool ) const {
	return {};
}

orra::weather::Exposure orra::City::exposure( V3 ) const {
	return {};
}
