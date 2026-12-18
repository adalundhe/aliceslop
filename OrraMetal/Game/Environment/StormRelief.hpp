#pragma once
#include "Game/City/Berth.hpp"
#include "Game/City/Backwater.hpp"
#include "Resources/Generated/Outfall.hpp"
#include <numbers>

namespace orra::environment {
// Survey of a combined street drain at the head of a pound or the
// district loading yard. Points are centimetres from the parcel's
// low corner. Stage is a signed Z and never depth below the pavement.
// The downward outlet and the high side relief have distinct throats.
struct StormRelief {
	static bool present( int x, int y, const City::Reach& r ) {
		return r.right > r.left && ( Backwater::present( r ) || Berth::at( x, y, r ).use == Berth::Use::Lift );
	}
	static constexpr const auto& source = resources::Outfall::Intercept;
	static constexpr unsigned member = 5;
	static constexpr float kerb = source.data.kerb;
	static constexpr V3 chamberLow = source.data.chamberLow;
	static constexpr V3 chamberHigh = source.data.chamberHigh;
	static constexpr V3 grate = source.data.grate;
	static constexpr V3 catchLow = source.data.catchLow;
	static constexpr V3 catchHigh = source.data.catchHigh;
	static constexpr V3 approach = source.data.approach;
	static constexpr V3 entry = source.data.entry;
	static constexpr float approachWidth = source.data.approachWidth;
	static constexpr float approachSoffit = source.data.approachSoffit;
	static constexpr V3 lip = source.data.lip;
	static constexpr V3 toe = source.data.toe;
	static constexpr float bore = source.data.bore;
	static constexpr float wall = source.data.wall;
	static constexpr V3 run = source.data.run;
	static constexpr V3 crest = source.data.crest;
	static constexpr V3 seat = source.data.seat;
	static constexpr float clear = source.data.clear;
	static constexpr float crown = source.data.crown;
	static constexpr float soffit = source.data.soffit;
	static constexpr float sillLength = source.data.sillLength;
	static constexpr float expansionY = source.data.expansionY;
	static constexpr V3 shaft = source.data.shaft;
	static constexpr V3 closed = source.data.closed;
	static constexpr V3 half = source.data.half;
	static constexpr V3 datum = source.data.datum;
	static constexpr V2 grateSize{ source.data.grateWidth, source.data.grateDepth };
	static constexpr V3 axis{ 1, 0, 0 }, toward{ 0, -1, 0 };
	static constexpr float closedRad = 0, openRad = source.data.openDegrees * std::numbers::pi_v<float> / 180;
};
} // namespace orra::environment
