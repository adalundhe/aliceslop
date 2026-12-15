// Explicit dry stage for the small solver fixtures that provide their
// own planes and stairs. WeatherTest and ExchangeTest link City.cpp.
#include "City.hpp"

orra::weather::Exposure orra::City::exposure( V3 ) const {
	return {};
}
