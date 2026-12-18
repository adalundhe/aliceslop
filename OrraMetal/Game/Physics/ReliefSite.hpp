#pragma once
#include "Game/City/City.hpp"
#include "Game/Physics/Interceptor.hpp"
#include "Game/Environment/StormRelief.hpp"

namespace orra::physics::drainage {
// Convert the construction survey to SI once. No camera or parcel
// switches in hydraulics. No part is allowed to discharge uphill.
inline Spillway surveyed( uint32_t owner, double sillM, const environment::StormRelief& a = {},
						  const FlapMetal& iron = resources::SluiceMetal::CastTideLeaf ) {
	const auto& fresh = ::engine::physics::thermo::catalog::FreshWater;
	const auto state = liquids::evaluate( fresh, 293.15, liquids::atmospherePa );
	const auto height = []( V3 p ) { return .01 * double( p.z ); };
	const auto section = [&]( double w, double d, double z0, double z1 ) {
		Geometry shape{ z0, z1, sillM, sillM + .05, w * d, 2. * ( w + d ), w * d };
		return Section{ shape, {}, {}, liquids::atmospherePa, &fresh };
	};
	auto g = section( .01 * ( a.catchHigh.x - a.catchLow.x ), .01 * ( a.catchHigh.y - a.catchLow.y ),
					  height( a.catchLow ), sillM );
	// The road owns water above the rim. A short pressure slot on
	// the vented pit holds only a yet-to-be-accepted reverse payment.
	g.shape.neckM2 = g.shape.planM2 * 9.80665 * state.densityKgM3 * ( sillM - g.shape.bottomM ) / state.bulkPa;
	auto main = section( .01 * ( a.chamberHigh.x - a.chamberLow.x ), .01 * ( a.chamberHigh.y - a.chamberLow.y ),
						 height( a.chamberLow ), height( a.chamberHigh ) );
	const double foot = .01 * ( a.bore + 2. * a.wall );
	main.shape.pierM2 = foot * foot;
	main.shape.pierRiseM = height( a.lip ) - height( a.chamberLow );
	const double floor = height( a.seat ), crest = height( a.crest );
	const double length = .01 * ( a.crest.y - a.seat.y ), width = .01 * a.clear;
	auto branch = section( width, length, floor, .01 * a.soffit );
	branch.shape.rampM = crest - floor;
	branch.shape.tableM2 = width * .01 * a.sillLength;
	branch.shape.roofRiseM = .01 * ( a.crown - a.soffit );
	branch.shape.roofM2 = width * .01 * ( a.expansionY - a.seat.y );
	const double throat = .01 * a.approachWidth;
	auto connection =
		section( throat, .01 * double( a.entry.x - a.approach.x ), height( a.entry ), .01 * a.approachSoffit );
	connection.shape.rampM = height( a.approach ) - height( a.entry );
	// For closed vessels use measured volume divided by liquid bulk
	// modulus for the compliance of the pressure grade above the roof.
	for ( auto* q : { &connection, &main, &branch } ) {
		auto& c = q->shape;
		const double volume = c.body( c.shoulderM - c.bottomM ) + .5 * c.roofM2 * c.roofRiseM;
		c.neckM2 = volume * 9.80665 * state.densityKgM3 / state.bulkPa;
	}
	const Sluice hatch{ floor,	   .01 * a.crown, height( a.shaft ), .01 * ( a.closed.z - a.half.z ), width,
						a.openRad, &iron };
	const auto mouth = [&]( V3 p ) {
		return Window{ height( p ), throat, .01 * ( a.approachSoffit - p.z ), iron.data.contraction };
	};
	return { owner,
			 g,
			 connection,
			 main,
			 branch,
			 mouth( a.approach ),
			 mouth( a.entry ),
			 hatch,
			 height( a.lip ),
			 height( a.toe ),
			 height( a.run ),
			 a.bore * .01,
			 crest,
			 width };
}
} // namespace orra::physics::drainage
