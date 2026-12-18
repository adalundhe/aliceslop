#pragma once

// The city and its weather, for drawing a map: the plan of districts and land use, the parcels loaded now,
// the ground round a point, the storms to come and the clock that brings them. world.places has the sites to
// pin. These keep the rules at the top of RemoteViews.hpp and use its helpers.
//
// Positions go by axis and never by compass, because the game has two norths. The window title and the
// apparitions' prompts call -Y north. The city's construction, water and storms call +Y north.

#include "Engine/Remote/Protocol.hpp"
#include "Game/City/City.hpp"
#include "Game/City/Exposure.hpp"
#include "Game/City/StaticTile.hpp"
#include "Game/City/Storm.hpp"
#include "Game/Runtime/RemoteValues.hpp"
#include "Game/Runtime/RemoteViews.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace game::orra::runtime {

namespace detail::world {

// The city's plan, centred on the world's origin: half its extent and the side of a parcel in metres, and the
// parcels it has along each axis.
inline constexpr double planHalfXM = ::orra::StaticTile::halfWidth, planHalfYM = ::orra::StaticTile::halfDepth;
inline constexpr double parcelSideM = ::orra::City::source.data.parcelMetres;
inline constexpr int64_t parcelsAlongX =
	2 * ::orra::StaticTile::halfWidth / ::orra::City::source.data.parcelMetres;
inline constexpr int64_t parcelsAlongY =
	2 * ::orra::StaticTile::halfDepth / ::orra::City::source.data.parcelMetres;

// The most cells in one plan. The whole city fits at 160 by 120; at one cell a parcel it is seven strips of
// 400 by 48.
inline constexpr int64_t mostMapped = 19200;

// The most points in one grid. Each asks the wall index for a body's room and for a ceiling.
inline constexpr int64_t mostGridded = 256;

// The names of City::Use in its own order, so a cell's digit is the enumerator.
inline constexpr std::array<std::string_view, 6> landUseNames{ "terrace", "court",	"cemetery",
															   "quay",	  "chapel", "landmark" };
static_assert( size_t( ::orra::City::Use::Court ) == 1 && size_t( ::orra::City::Use::Cemetery ) == 2 &&
				   size_t( ::orra::City::Use::Quay ) == 3 && size_t( ::orra::City::Use::Chapel ) == 4 &&
				   size_t( ::orra::City::Use::Landmark ) + 1 == landUseNames.size(),
			   "landUseNames must follow City::Use" );

// One column or row of a plan: where its middle lies, the parcel there, and the first and last it touches.
struct PlanLine {
	double middleM = 0.;
	int parcel = 0, first = 0, last = 0;
};

[[nodiscard]] inline std::vector<PlanLine> planLines( double lowM, double sizeM, int64_t count, double halfM ) {
	const int edge = static_cast<int>( halfM / parcelSideM );
	const auto inside = [edge]( double parcel ) {
		return std::clamp( static_cast<int>( parcel ), -edge, edge - 1 );
	};
	// Cells seldom divide evenly. One that ends on a parcel's edge, give or take the rounding, stops there.
	constexpr double slack = 1.e-6;
	const double step = sizeM / static_cast<double>( count );
	std::vector<PlanLine> lines;
	lines.reserve( static_cast<size_t>( count ) );
	for ( int64_t i = 0; i < count; ++i ) {
		const double low = lowM + step * static_cast<double>( i ), middle = low + .5 * step;
		const int first = inside( std::floor( low / parcelSideM + slack ) );
		const int last = inside( std::ceil( ( low + step ) / parcelSideM - slack ) - 1. );
		lines.push_back(
			{ middle, inside( std::floor( middle / parcelSideM ) ), first, std::max( first, last ) } );
	}
	return lines;
}

inline void cityPlanMethods( remote::Registry& methods ) {
	// Land use follows from the city's seed and never changes, so each parcel is worked out once and kept.
	static constexpr uint8_t unread = 0xff;
	const std::string cap = "columns times rows is at most " + std::to_string( mostMapped ) + ".";
	methods.add( Method{
		"world.map",
		"Draws the city's plan as a raster over an area in metres, the whole city when none is given. It is "
		"fixed for a build, so one reading can be kept. Rows run from the lowest Y and cells from the lowest "
		"X. district and landUse hold one character a cell, 0 for the first name in districts or landUses, "
		"read under the cell's middle; water is 1 where the cell touches a parcel with a canal. Facing +X, +Y "
		"is on the right, so rows drawn down the page match the screen. The window title calls -Y north and "
		"the city's source calls +Y north, so nothing is named by compass.",
		Access::Read,
		schema::object(
			{ { "columns", schema::integer( 1, parcelsAlongX, "Cells along X. " + cap ) },
			  { "rows",
				schema::integer( 1, parcelsAlongY, "Cells along Y. Square cells when left out. " + cap ),
				false },
			  { "xM",
				schema::number( -planHalfXM, planHalfXM - parcelSideM,
								"The area's lowest world X, in metres. The city's edge when left out." ),
				false },
			  { "yM",
				schema::number( -planHalfYM, planHalfYM - parcelSideM,
								"The area's lowest world Y, in metres. The city's edge when left out." ),
				false },
			  { "widthM",
				schema::number( 1., 2. * planHalfXM,
								"How far the area runs along X, in metres. To the city's edge when left out." ),
				false },
			  { "depthM",
				schema::number( 1., 2. * planHalfYM,
								"How far the area runs along Y, in metres. To the city's edge when left out." ),
				false } } ),
		schema::any(),
		[kept = std::vector<uint8_t>( static_cast<size_t>( parcelsAlongX * parcelsAlongY ), unread ),
		 names = std::vector<std::string_view>()]( const Json& params, Call& ) mutable {
			const double lowX = params.at( "xM" ).number( -planHalfXM );
			const double lowY = params.at( "yM" ).number( -planHalfYM );
			const double sizeX = std::min( params.at( "widthM" ).number( 2. * planHalfXM ), planHalfXM - lowX );
			const double sizeY = std::min( params.at( "depthM" ).number( 2. * planHalfYM ), planHalfYM - lowY );
			const int64_t columns = params.at( "columns" ).integer();
			const int64_t square = std::llround( static_cast<double>( columns ) * sizeY / sizeX );
			const int64_t rows = params.at( "rows" ).integer( std::clamp<int64_t>( square, 1, parcelsAlongY ) );
			if ( columns * rows > mostMapped )
				return remote::fail( remote::code::invalidParams,
									 "That is " + std::to_string( columns * rows ) +
										 " cells and one reply holds at most " + std::to_string( mostMapped ) +
										 ". Ask for fewer columns or rows, or read the area in strips with yM, "
										 "depthM and rows." );

			const auto use = [&kept]( int x, int y ) {
				uint8_t& here = kept[static_cast<size_t>( ( y + parcelsAlongY / 2 ) * parcelsAlongX + x +
														  parcelsAlongX / 2 )];
				if ( here == unread )
					here = static_cast<uint8_t>( ::orra::City::landUse( x, y ) );
				return here;
			};
			// Names join the list as they are met and stay, so strips read one after another agree.
			const auto district = [&names]( double xM, double yM ) {
				const std::string_view name = ::orra::City::district(
					simd_float3{ static_cast<float>( 100. * xM ), static_cast<float>( 100. * yM ), 0.f } );
				auto at = std::find( names.begin(), names.end(), name );
				if ( at == names.end() )
					at = names.insert( names.end(), name );
				return at - names.begin();
			};
			const std::vector<PlanLine> across = planLines( lowX, sizeX, columns, planHalfXM );
			const std::vector<PlanLine> along = planLines( lowY, sizeY, rows, planHalfYM );
			Json districtRows = Json::array(), useRows = Json::array(), waterRows = Json::array();
			for ( const PlanLine& row : along ) {
				std::string districtRow, useRow, waterRow;
				for ( std::string* text : { &districtRow, &useRow, &waterRow } )
					text->reserve( across.size() );
				for ( const PlanLine& column : across ) {
					districtRow.push_back( static_cast<char>( '0' + district( column.middleM, row.middleM ) ) );
					useRow.push_back( static_cast<char>( '0' + use( column.parcel, row.parcel ) ) );
					bool water = false;
					for ( int y = row.first; y <= row.last && !water; ++y )
						for ( int x = column.first; x <= column.last && !water; ++x )
							water = use( x, y ) == static_cast<uint8_t>( ::orra::City::Use::Quay );
					waterRow.push_back( water ? '1' : '0' );
				}
				districtRows.push( std::move( districtRow ) );
				useRows.push( std::move( useRow ) );
				waterRows.push( std::move( waterRow ) );
			}
			Json districts = Json::array(), landUses = Json::array();
			for ( const std::string_view name : names )
				districts.push( name );
			for ( const std::string_view name : landUseNames )
				landUses.push( name );
			const auto metres = []( double x, double y ) {
				return Json::array().push( rounded( x, 1000. ) ).push( rounded( y, 1000. ) );
			};
			return remote::ok( Json::object()
								   .set( "lowM", metres( lowX, lowY ) )
								   .set( "sizeM", metres( sizeX, sizeY ) )
								   .set( "cellM", metres( sizeX / static_cast<double>( columns ),
														  sizeY / static_cast<double>( rows ) ) )
								   .set( "parcelM", parcelSideM )
								   .set( "columns", columns )
								   .set( "rows", rows )
								   .set( "districts", std::move( districts ) )
								   .set( "landUses", std::move( landUses ) )
								   .set( "district", std::move( districtRows ) )
								   .set( "landUse", std::move( useRows ) )
								   .set( "water", std::move( waterRows ) ) );
		} } );
}

template <class Game> void parcelMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"world.parcels",
		"Lists the parcels loaded now, nearest the player first: x and y counted in 50 metre squares from the "
		"world's origin, detail from 0 for nearest to 3 for farthest, the gas lamps, the triangles and bytes "
		"of mesh uploaded, and the corners of the box round that mesh in world centimetres. total counts "
		"every parcel and omitted those left out.",
		Access::Read, schema::object( { { "limit", limitOf( "parcels" ), false } } ), schema::any(),
		[g]( const Json& params, Call& ) {
			const auto parcels = g->city.parcels();
			simd_float3 from = g->rig.position;
			from.z = 0.f;
			const auto order =
				nearest( parcels.size(), static_cast<size_t>( params.at( "limit" ).integer( usualListed ) ),
						 from, [&parcels]( uint32_t i ) -> simd_float3 {
							 return simd_float3{ static_cast<float>( parcels[i].x ) + .5f,
												 static_cast<float>( parcels[i].y ) + .5f, 0.f } *
									::orra::City::block;
						 } );
			Json list = Json::array();
			for ( const auto& [squared, index] : order ) {
				const ::orra::City::Parcel& parcel = parcels[index];
				const auto& mesh = g->streets.at( parcel.slot );
				const bool built = mesh.count != 0;
				list.push(
					Json::object()
						.set( "x", parcel.x )
						.set( "y", parcel.y )
						.set( "detail", parcel.lod )
						.set( "lamps", g->city.lightCount( parcel ) )
						.set( "triangles", mesh.count / 3 )
						.set( "bytes", static_cast<uint64_t>( mesh.vertices.length + mesh.indices.length ) )
						.set( "lowCm", built ? centimetres( parcel.origin + parcel.low ) : Json() )
						.set( "highCm", built ? centimetres( parcel.origin + parcel.high ) : Json() )
						.set( "distanceCm", rounded( std::sqrt( squared ), 1. ) ) );
			}
			return remote::ok( Json::object()
								   .set( "total", parcels.size() )
								   .set( "omitted", parcels.size() - order.size() )
								   .set( "parcels", std::move( list ) ) );
		} } );
}

// The level of detail the parcel at a point is loaded at, or -1 where none is.
[[nodiscard]] inline int detailAt( const ::orra::City& city, simd_float3 at ) {
	const int x = static_cast<int>( std::floor( at.x / ::orra::City::block ) );
	const int y = static_cast<int>( std::floor( at.y / ::orra::City::block ) );
	for ( const ::orra::City::Parcel& parcel : city.parcels() )
		if ( parcel.x == x && parcel.y == y )
			return parcel.lod;
	return -1;
}

// Whether the body City::canStand tests has room on a floor. That call answers false for every point outside
// the player's own 25 m cell, so this asks City::room, which answers wherever walls are loaded. Asking from
// one stair rise up lets the same low kerbs pass underfoot.
[[nodiscard]] inline bool standingRoom( const ::orra::City& city, simd_float3 ground ) {
	constexpr float radiusCm = 28.f, heightCm = 169.f, riseCm = ::orra::City::stairRiseCm;
	return city.room( ground + simd_float3{ 0.f, 0.f, riseCm }, radiusCm, heightCm - riseCm );
}

template <class Game> void groundGridMethods( remote::Registry& methods, Game* g ) {
	const double halfWidth = ::orra::City::width * .5, halfDepth = ::orra::City::depth * .5;
	const std::string cap = "columns times rows is at most " + std::to_string( mostGridded ) + ".";
	methods.add( Method{
		"world.grid",
		"Samples the ground on a small grid round a point: the floor and ceiling in centimetres, whether the "
		"player fits standing there, and the air temperature and wind at that floor. Rows run from the lowest "
		"Y and points from the lowest X. detail and standable hold one character a point. detail is the level "
		"the parcel there is loaded at, or - where none is: walls are whole at 0, lack some posts at 1 and "
		"are missing beyond. standable is 1 or 0, or ? where walls are missing, and there ceilingCm is null; "
		"50000 is open sky. Solid earth below the street has no walls, so it reads 1.",
		Access::Read,
		schema::object(
			{ { "x", schema::number( -halfWidth, halfWidth, "World X of the grid's middle, in centimetres." ) },
			  { "y", schema::number( -halfDepth, halfDepth, "World Y of the grid's middle, in centimetres." ) },
			  { "z", schema::number( -2000., 50000.,
									 "The height of the feet, which picks the level where floors lie one over "
									 "another. The street is 0, the cistern -512 and the conduit -1024." ) },
			  { "stepCm", schema::number( 1., 2500., "The distance between points." ) },
			  { "columns", schema::integer( 1, mostGridded, "Points along X. " + cap ) },
			  { "rows", schema::integer( 1, mostGridded, "Points along Y. " + cap ) } } ),
		schema::any(), [g]( const Json& params, Call& ) {
			const int64_t columns = params.at( "columns" ).integer(), rows = params.at( "rows" ).integer();
			if ( columns * rows > mostGridded )
				return remote::fail( remote::code::invalidParams,
									 "That is " + std::to_string( columns * rows ) +
										 " points and one grid holds at most " + std::to_string( mostGridded ) +
										 ". Ask for fewer columns or rows, or a longer stepCm." );
			const double step = params.at( "stepCm" ).number();
			const double lowX = params.at( "x" ).number() - .5 * step * static_cast<double>( columns - 1 );
			const double lowY = params.at( "y" ).number() - .5 * step * static_cast<double>( rows - 1 );
			const float feet = static_cast<float>( params.at( "z" ).number() );
			Json details = Json::array(), stands = Json::array(), floors = Json::array(),
				 ceilings = Json::array(), airs = Json::array(), windsX = Json::array(), windsY = Json::array();
			for ( int64_t row = 0; row < rows; ++row ) {
				std::string detailRow, standRow;
				Json floorRow = Json::array(), ceilingRow = Json::array(), airRow = Json::array(),
					 windXRow = Json::array(), windYRow = Json::array();
				for ( int64_t column = 0; column < columns; ++column ) {
					simd_float3 ground{ static_cast<float>( lowX + step * static_cast<double>( column ) ),
										static_cast<float>( lowY + step * static_cast<double>( row ) ), feet };
					ground.z = g->city.floor( ground );
					const int level = detailAt( g->city, ground );
					const bool walled = level == 0 || level == 1;
					const ::orra::weather::Climate air = g->city.climate( ground );
					detailRow.push_back( level < 0 ? '-' : static_cast<char>( '0' + level ) );
					standRow.push_back( !walled ? '?' : standingRoom( g->city, ground ) ? '1' : '0' );
					floorRow.push( rounded( ground.z, 100. ) );
					ceilingRow.push( walled ? rounded( g->city.ceiling( ground ), 100. ) : Json() );
					airRow.push( rounded( air.airC, 100. ) );
					windXRow.push( rounded( air.windMps.x, 100. ) );
					windYRow.push( rounded( air.windMps.y, 100. ) );
				}
				details.push( std::move( detailRow ) );
				stands.push( std::move( standRow ) );
				floors.push( std::move( floorRow ) );
				ceilings.push( std::move( ceilingRow ) );
				airs.push( std::move( airRow ) );
				windsX.push( std::move( windXRow ) );
				windsY.push( std::move( windYRow ) );
			}
			return remote::ok(
				Json::object()
					.set( "lowCm", Json::array().push( rounded( lowX, 100. ) ).push( rounded( lowY, 100. ) ) )
					.set( "stepCm", rounded( step, 100. ) )
					.set( "columns", columns )
					.set( "rows", rows )
					.set( "detail", std::move( details ) )
					.set( "standable", std::move( stands ) )
					.set( "floorCm", std::move( floors ) )
					.set( "ceilingCm", std::move( ceilings ) )
					.set( "airC", std::move( airs ) )
					.set( "windXMps", std::move( windsX ) )
					.set( "windYMps", std::move( windsY ) ) );
		} } );
}

// The weather front turns this many times in a day, and two storms cross the city in each turn.
inline constexpr int frontsADay = ::orra::weather::Sky::daySeconds / ::orra::weather::Sky::loopSeconds;
inline constexpr int64_t stormsADay = 2 * frontsADay;

template <class Game> void stormTrackMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"weather.tracks",
		"Reads the storm over the city now, or null, and the storms of the coming day, soonest first. Each "
		"crosses in a straight line in under two minutes: the seconds until it opens, the clock it starts and "
		"ends at, its centre at both, and when and where its first lightning falls. Positions are world X and "
		"Y in centimetres, and a storm reaches radiusM from its centre. weather.set moves the clock to one.",
		Access::Read,
		schema::object( { { "limit",
							schema::integer( 1, stormsADay,
											 "How many storms to list. The whole coming day when left out." ),
							false } } ),
		schema::any(), [g]( const Json& params, Call& ) {
			using ::orra::weather::Sky;
			using ::orra::weather::Track;
			const auto& storm = ::orra::weather::estuary.data;
			const ::orra::weather::Cell over = g->city.sky.cell;
			const double clock = dayPhaseSeconds( g->city );
			// The short test shower has no storms.
			const int64_t total = g->city.sky.trial ? 0 : stormsADay;
			const int64_t wanted = std::min( total, params.at( "limit" ).integer( stormsADay ) );
			Json list = Json::array();
			for ( int n = 2 * ( static_cast<int>( clock ) / Sky::loopSeconds );
				  static_cast<int64_t>( list.size() ) < wanted; ++n ) {
				const int turn = n / 2;
				const Track track = Track::sweep( static_cast<unsigned>( turn % frontsADay ), n % 2 != 0 );
				const double begin = static_cast<double>( turn ) * Sky::loopSeconds;
				const double opens = begin + track.opening(), closes = begin + track.closing();
				if ( closes <= clock )
					continue;
				const auto clockAt = []( double seconds ) {
					return rounded( std::fmod( seconds, static_cast<double>( Sky::daySeconds ) ), 100. );
				};
				const auto centreAt = [&]( float seconds ) {
					return xy( track.sample( seconds, storm ).centreCm.xy, 1. );
				};
				list.push( Json::object()
							   .set( "serial", track.serial )
							   .set( "inSeconds", rounded( std::max( 0., opens - clock ), 10. ) )
							   .set( "startsSeconds", clockAt( opens ) )
							   .set( "endsSeconds", clockAt( closes ) )
							   .set( "fromCm", centreAt( track.opening() ) )
							   .set( "toCm", centreAt( track.closing() ) )
							   .set( "strikeSeconds", clockAt( begin + track.firstSeconds ) )
							   .set( "strikeCm", xy( track.anchorCm.xy, 1. ) ) );
			}
			Json now;
			if ( over.strength > 0.f )
				now = Json::object()
						  .set( "strength", rounded( over.strength ) )
						  .set( "centreCm", xy( over.centreCm.xy, 1. ) )
						  .set( "velocityMps", xy( over.axis * storm.speedMps, 100. ) );
			const int64_t listed = static_cast<int64_t>( list.size() );
			return remote::ok( Json::object()
								   .set( "clockSeconds", rounded( clock, 100. ) )
								   .set( "radiusM", rounded( storm.radiusM, 10. ) )
								   .set( "speedMps", rounded( storm.speedMps, 100. ) )
								   .set( "now", std::move( now ) )
								   .set( "total", total )
								   .set( "omitted", total - listed )
								   .set( "tracks", std::move( list ) ) );
		} } );
}

template <class Game> void weatherClockMethods( remote::Registry& methods, Game* g ) {
	const remote::Registry* const registry = &methods;
	methods.add( Method{
		"weather.set",
		"Moves the time of day, and with it the sky, the weather front, the storms and the draught in the gas "
		"lamps, as launching with --climate does. The player, loose props and water already on the ground stay "
		"as they are and meet the new weather from there; world.goto rebuilds the ground for the new hour. "
		"Only a review session allows it, and not while a recording is running.",
		Access::Write,
		schema::object(
			{ { "clockSeconds",
				schema::integer( 0, ::orra::weather::Sky::daySeconds - 1,
								 "The time of day in whole seconds. The clock starts at 23:00 and 180 make an "
								 "hour, so noon is 2340. The first 12 stand still and read 0, and days counts "
								 "from 0 again." ),
				false } } ),
		schema::any(), [g, registry]( const Json& params, Call& call ) {
			if ( params.has( "clockSeconds" ) ) {
				if ( Reply gate = permitted( g, { "move the clock", "moving the clock" } ); !gate )
					return gate;
				if ( g->city.sky.trial )
					return remote::fail( remote::code::unavailable,
										 "This session runs the short test shower, which has no time of day. "
										 "Relaunch the game without --rain-test to move the clock." );
				g->city.startWeather( static_cast<int>( params.at( "clockSeconds" ).integer() ) );
				// Each lamp's next reading of the wind is dated by the clock that just moved. Streaming a
				// district dates them afresh and keeps every valve and mantle.
				g->gasService.stream( g->entities, g->city );
			}
			const Method* state = registry->find( "weather.get" );
			return state ? state->handler( Json::object(), call ) : remote::ok();
		} } );
}

} // namespace detail::world

// Registers every method in this file. Called once, beside bindViews.
template <class Game> void bindWorld( remote::Registry& methods, Game* g ) {
	detail::world::cityPlanMethods( methods );
	detail::world::parcelMethods( methods, g );
	detail::world::groundGridMethods( methods, g );
	detail::world::stormTrackMethods( methods, g );
	detail::world::weatherClockMethods( methods, g );
}

} // namespace game::orra::runtime
