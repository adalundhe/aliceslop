#pragma once
#include "Engine/Core/Config.hpp"
#include "Game/Runtime/Shared.h"
#include "Game/City/Exposure.hpp"
#include "Engine/Physics/Thermo/LiquidCondition.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Physics/Collision/StaticQBVH4.hpp"
#include "Game/City/StaticTile.hpp"
#include "Game/Environment/GasView.hpp"
#include "Game/Lighting/FixturePlacement.hpp"
#include "Game/Characters/Locomotion/TravelSurface.hpp"
#include "Game/City/DrainFace.hpp"
#include <span>
#include <array>
#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <utility>
#include <type_traits>

namespace game::orra::city {
struct CityConfig;
}
namespace orra {

// Stair heights and collision use the same coordinates and units as the
// visible masonry. Query floor with the character's feet at the previous Z.
class City {
public:
	City() = default;
	explicit City( const ::game::orra::city::CityConfig& settings );
	static constexpr int stairRiseCm = 16;
	static constexpr auto& source = StaticTile::source;
	static constexpr float width = 2.f * StaticTile::halfWidth * StaticTile::centimetres;
	static constexpr float depth = 2.f * StaticTile::halfDepth * StaticTile::centimetres;
	static constexpr float block = source.data.parcelMetres * StaticTile::centimetres;
	// The kit, route anchors and crossing patterns are authored on 50 m parcels.
	static_assert( source.data.parcelMetres == 50 && source.data.chapelPeriod > 0 &&
				   source.data.cemeteryPeriod > 2 && source.data.courtPeriod > 2 );
	// Front of the first lancet in the south wall of Bell Street chapel.
	struct Clerestory {
		V3 sill;
		float radius, height;
		V3 tint;
		V3 target;
		float strength;
		static constexpr float scale = WindowScale, nearPlane = WindowNearCm;
		V3 aim() const { return target; }
		V3 source() const { return sill + V3{ 0, -12, .5f * ( height + radius ) }; }
	};
	static constexpr Clerestory bellWindow{ { 1340, 1170, 485 }, 92, 343, { .655f, .781f, 1.f },
											{ 120, 0, 100 },	 1.f };
	static constexpr int choirX = 39, choirY = 69;
	static constexpr Clerestory choirWindow{
		{ choirX * block + 3650, choirY* block + 3750, 485 }, 92,  343, { .36f, .57f, 1.f },
		{ choirX * block + 3160, choirY* block + 3180, 490 }, .30f };
	bool hasWindow() const { return windowLoaded.has_value(); }
	const Clerestory& window() const { return windowLoaded ? *windowLoaded : bellWindow; }
	float windowAtEye( V3 eye, V3 forward ) const;
	// Front-facing incident power for pupil adaptation. World coordinates
	// in centimetres, independent of camera position and shadow selection.
	float gasAtEye( V3 eye, V3 forward, const gas::View& service = {} ) const;
	using Fixture = Resource<resources::Fixture::Data>;
	std::vector<const Fixture*> fixtures;
	std::vector<fixture::Placement> placement;
	std::vector<V4> lights; // position (cm), relative gas intensity

	// At most 11 x 11 parcels per window. Keep the last window too, so a
	// reversal at a streaming boundary can reuse every detail level.
	static constexpr size_t capacity = 2 * 11 * 11;
	// A copy of the geometric run and rise, owned by the streamed
	// parcel. Flight direction is from the first tread to the last.
	struct Flight {
		V3 start{};
		V2 axis{};
		int count = 0;
		float run = 0, rise = 0;
		float along( V2 p ) const { return simd_dot( p - start.xy, axis ); }
		float height( int index ) const { return start.z + rise * std::clamp( index + 1, 0, count ); }
	};
	Flight approach( V3 feet ) const {
		for ( const auto& f : flights ) {
			const V2 d = feet.xy - f.start.xy;
			const float x = f.along( feet.xy );
			if ( x < -205.f || x > f.run * f.count + 205.f ||
				 std::abs( d.y * f.axis.x - d.x * f.axis.y ) > 153.f )
				continue;
			if ( std::abs( feet.z - f.height( int( std::floor( x / f.run ) ) ) ) < 1.f )
				return f;
		}
		return {};
	}
	// Physical bounds use parcel coordinates, including at the remote
	// limits of the city. Navigation can have a different clearance.
	enum class Matter : uint8_t { Stone, Iron, Wood, Glass, Water };
	// A wet face belongs to one pier, wall or vessel. Its four corners
	// follow the rise of each end even when the bow rakes in above the bed.
	// The resident parcel origin is distinct from its cadastral low corner.
	struct WaterEdge {
		V3 a, b, topA, topB;
		V2 intoWater;
		Matter material;
		uint64_t owner;
		V2 atA( float height ) const {
			return a.xy + ( topA.xy - a.xy ) * std::clamp( ( height - a.z ) / ( topA.z - a.z ), 0.f, 1.f );
		}
		V2 atB( float height ) const {
			return b.xy + ( topB.xy - b.xy ) * std::clamp( ( height - b.z ) / ( topB.z - b.z ), 0.f, 1.f );
		}
	};

	struct Boundary {
		V3 centre, half;
		Matter matter;
		float lampZ = 0.f; // cm, same fixture support exclusion as gasAtEye()
		// A nonzero index count selects this parcel's emitted triangles
		// for light occlusion. Collision continues to use the box.
		uint32_t opticalFirst = 0, opticalCount = 0;
		bool streetReceiver = false; // actual grade paving, same as mat 41 / uv.w -3
									 // A grate bears loads as a single fitting. Storm water sees
		// the bars and gaps registered on the corresponding inlet.
		bool streetGrate = false;
		bool liquidBed = false;	  // Horizontal solid bearing of an exposed liquid.
		float spillDepthCm = 0.f; // First open bank above this bed, independent of a closed bridge roof.
		physics::liquids::Placement liquid{}; // Optional immutable override for Matter::Water.
	};
	static bool opaqueForGas( const Vertex& vertex );
	// Static discharge mouths. The owning parcel can use its northeast
	// corner as the mesh anchor. Add Parcel::origin once for world cm.
	enum class Source : uint8_t { Hearth, Boiler, Drain, Brazier };
	// Local lip endpoints are the lowest spill edge of a pitched catchment.
	// areaM2 is horizontal sky-visible plan area. Available after stream().
	struct Drip {
		V3 a, b;
		float areaM2;
		uint32_t id;
		// The upper skin's lowest corner, full span along the eaves and
		// vector up to the ridge. In local cm the capture face is
		// top + s * spanCm + t * uphill, with s,t in [0,1]. The launch
		// segment a..b may be shorter and below the weathering surface.
		V3 uphill{}, top{}, spanCm{};
		// Area-weighted centroid in local cm on the upper surface.
		// For exterior forcing only. A centroid may lie beneath a chimney.
		V3 rainCm{};
	};
	// A directing spout is a subset of the registered drips. Its key
	// is the drip's existing identity. The water boundary is a local
	// receiver hint valid only on this published parcel. Coordinates
	// are mesh-relative centimetres and the tangent points downstream.
	struct Fall {
		uint32_t dripId, waterBoundary;
		V3 mouth, tangent;
	};
	// The two raw indices are valid only for this resident page. Neither
	// is a discharge receipt. Port zero is never a legal outlet id.
	struct StormPort {
		uint32_t portId{}, runBoundary{}, waterBoundary{};
	};
	struct Outlet {
		V3 centre;
		uint32_t id;
		float radiusCm;
		Source source;
		street_grate::Face inlet{};
	};
	// Authored closed pose, not an active entity. The points and
	// frame axes refer to the uploaded parcel. Add Parcel::origin once
	// to centre, pivot and grip. Boundary entries retain their established
	// convention of measuring from the low corner of the 50 m lot.
	struct Hinge {
		uint64_t id;
		V3 centre, halfSize, across, into, pivot, axis;
		float lowerRad, upperRad;
		Matter matter;
		uint32_t first, count;
		uint32_t boundaryFirst, boundaryCount, wallFirst, wallCount;
		V3 grip;
		bool hasPull;
		// Centre and rotation are independent in the rigid body solver.
		// Never derive a displaced surface from the hinge angle alone.
		V3 localVector( V3 vector ) const {
			return V3{ simd_dot( vector, across ), simd_dot( vector, into ), simd_dot( vector, axis ) };
		}
		V3 localPoint( V3 point ) const { return localVector( point - centre ); }
	};
	struct Cell {
		int x, y;
		bool operator==( const Cell& ) const = default;
	};
	[[nodiscard]] Cell streamCell() const { return current; }
	struct Parcel {
		int x, y, lod;
		size_t slot;
		V3 origin;	  // world cm
		V3 low, high; // local cm, both zero for an empty mesh
	};

	// Call before movement and again on relocation. The receiver owns a
	// parallel table of batches. Copy both tables together for replay.
	// Upload only on a cache miss, before the scratch mesh is reused.
	template <class Upload> bool stream( V3 centre, Upload&& upload ) {
		auto cell = locate( centre );
		if ( cell == current )
			return false;
		select( cell );
		// Issue only misses. Independent pages share the immutable kit,
		// never a writable mesh. A join precedes every ordered upload.
		std::array<PageBuild, 16> pages;
		size_t count = 0;
		auto publish = [&] {
			if ( !count )
				return;
			generate( { pages.data(), count } );
			for ( size_t j = 0; j < count; ++j ) {
				auto& page = pages[j];
				upload( std::as_const( *page.parcel ), std::as_const( page.mesh ) );
			}
			count = 0;
		};
		for ( auto& p : pending ) {
			if ( resident( p.slot ) )
				continue;
			pages[count++].parcel = &p;
			if ( count == pages.size() )
				publish();
		}
		publish();
		commit( cell );
		return true;
	}
	bool stream( V3 centre ) {
		return stream( centre, []( const Parcel&, const Mesh& ) {} );
	}
	uint32_t lightBegin( const Parcel& p ) const { return cache.at( p.slot ).lightBegin; }
	uint32_t lightCount( const Parcel& p ) const { return uint32_t( cache.at( p.slot ).lights.size() ); }
	std::span<const Parcel> parcels() const { return active; }
	// Available at upload and until this slot retires. Only detailed parcels
	// publish physical openings. No entity is needed to store an idle outlet.
	std::span<const Drip> drips( const Parcel& parcel ) const { return cache.at( parcel.slot ).drips; }
	std::span<const Outlet> outlets( const Parcel& parcel ) const { return cache.at( parcel.slot ).outlets; }
	// Mesh in shaft space. This is disjoint from the static street batch.
	const Mesh& stormLeaf( const Parcel& p ) const { return cache.at( p.slot ).lifted; }
	const StormPort* stormPort( const Parcel& p ) const {
		const auto& port = cache.at( p.slot ).relief;
		return port.portId ? &port : nullptr;
	}
	std::span<const Fall> falls( const Parcel& p ) const { return cache.at( p.slot ).falls; }
	std::span<const WaterEdge> waterEdges( const Parcel& p ) const { return cache.at( p.slot ).waterEdges; }
	std::span<const Hinge> hinges( const Parcel& parcel ) const { return cache.at( parcel.slot ).hinges; }
	uint32_t wallBegin( const Parcel& p ) const { return cache.at( p.slot ).wallBegin; }
	std::span<const Boundary> boundaries( const Parcel& parcel ) const {
		return cache.at( parcel.slot ).bounds;
	}
	// Closed XY overlap, including neighbouring overhangs and all Z levels.
	// Physics owns LOD 0 and 1. The index is zero-based in boundaries(p).
	// Borrowed references expire on the next stream of this City.
	template <class Visit> void forEachBoundary( StaticTile tile, Visit&& visit ) const {
		const auto* page = boundaryPage.get();
		if ( !page || !tile.inside() )
			return;
		const int x = tile.x - page->first.x, y = tile.y - page->first.y;
		if ( x < 0 || x >= page->width || y < 0 || y >= page->height )
			return;
		const auto& words = page->words;
		const int cell = y * page->width + x;
		for ( uint32_t i = words[cell]; i < words[cell + 1]; ++i ) {
			const uint32_t ref = words[i], index = ref & BoundaryPage::indexMask;
			const auto& entry = cache[ref >> BoundaryPage::indexBits];
			visit( entry.parcel, index, entry.bounds[index] );
		}
	}
	bool resident( size_t slot ) const { return slot < cache.size() && cache[slot].valid; }
	bool hasStreamedGeometry() const noexcept { return !walls.empty() || !sites.empty(); }
	std::span<const TravelSurface> supports() const { return sites; }
	static constexpr float standingTravelCm = 165.f;
	V3 collide( V3 from, V3 to, float radius ) const;
	// Preserve the same radius, axis sweep and rules for a low posture.
	// Height is the moving capsule, not the elevation of the camera.
	V3 travel( V3 from, V3 to, float radius, float height ) const;
	V3 measuredTravel( V3 from, V3 to, float radius, float height, auto& trace ) const;
	bool room( V3 feet, float radius, float height ) const {
		if ( !( radius > 0.f && height > 0.f && std::abs( feet.x ) <= width * .5f - radius &&
				std::abs( feet.y ) <= depth * .5f - radius && std::isfinite( feet.z ) ) )
			return false;
		if ( wallIndex ) {
			const V3 qLo{ feet.x - radius, feet.y - radius, feet.z + .125f };
			const V3 qHi{ feet.x + radius, feet.y + radius, feet.z + height };
			const float r2 = radius * radius;
			if ( wallIndex->allWalls.queryBoxAny( qLo, qHi, ~0u, [&]( const physics::BroadphaseBody& hit ) {
					 const auto& wall = walls[hit.userIndex];
					 if ( feet.z + height <= wall.low.z || feet.z + .125f >= wall.high.z )
						 return false;
					 const V2 gap = feet.xy - simd_clamp( feet.xy, wall.low.xy, wall.high.xy );
					 return simd_length_squared( gap ) < r2;
				 } ) )
				return false;
		}
		return ceiling( feet, radius ) >= feet.z + height;
	}
	// A stationary player has no swept axis. Validate against the loaded stone.
	bool canStand( V3 feet ) const;
	float floor( V3 pos ) const;
	static bool hasBasin( int x, int y );
	// Local cm. left/right bound the water beneath the roads. west/east
	// bound open water between the parapets. An empty reach is dry land.
	struct Reach {
		static constexpr float datumCm = -57.f, copingCm = 13.f;
		float left = 0, right = 0, west = 0, east = 0;
		bool wet( V2 p ) const {
			return right > left && p.x >= left && p.x <= right && p.y >= 1750 && p.y <= 3320;
		}
		bool bridge( float x ) const { return x < west || x > east || std::abs( x - 2500.f ) <= 202.5f; }
	};
	static Reach reach( int x, int y );
	enum class Use { Terrace, Court, Cemetery, Quay, Chapel, Landmark };
	static Use landUse( int x, int y );
	// A stand belongs to the parcel south of the through road.
	static bool cabRank( int x, int y );
	// A corner taken out of one end wing. Signs point to the junction.
	// An occupied centre lies inside the released lot, in local cm.
	struct Forecourt {
		int side = 0, end = 0;
		float depth = 0;
		V3 centre() const {
			if ( !side )
				return {};
			return { side < 0 ? 1040.f : 3940.f, end < 0 ? 1440.f : 3890.f, 0 };
		}
	};
	static Forecourt forecourt( int x, int y );
	// Authoring coordinates in centimetres for a parcel with Use::Court.
	static V2 courtCentre( int x, int y );
	static bool opaqueForCamera( const Vertex& v );
	// Append the same far LOD used at the streaming boundary, in world cm.
	static void appendSkyline( Mesh& mesh, int x, int y );
	weather::Sky sky{};
	void startWeather( int seconds, bool shower = false ) { timeline.start( sky, seconds, shower ); }
	bool weatherFor( double elapsedSeconds, Registry* world = nullptr ) {
		return timeline.consume( sky, elapsedSeconds, world );
	}
	weather::Thunder thunder( V3 earCm ) const;
	uint64_t weatherRevision() const { return timeline.changes(); }
	uint64_t weatherDate() const { return timeline.date(); }
	// Dispatch an overdue climate appointment at the publication barrier.
	// No observer walk, even if several local intervals were skipped.
	template <class Agenda> bool weatherFor( double dt, Registry& world, Agenda& consumer ) {
		const bool changed = weatherFor( dt, &world );
		if ( changed && weatherDate() >= consumer.deadline() )
			consumer.wake( world, weatherDate() );
		return changed;
	}
	weather::Climate climate( V3 feet, bool respectCover = true ) const;
	static constexpr float shelterFloorCm = -80.f;
	bool shelteredAt( V3 p ) const { return p.z < shelterFloorCm || covered( p ); }
	// Emit world-centimetre supports at stream time. Test vertical thresholds
	// strictly. A roof triangle covers u>=0, v>=0 and u+v<=1.
	template <class Box, class Plane> void forEachShelter( Box box, Plane plane ) const {
		for ( const auto& b : shelters )
			box( b.low, b.high, b.threshold, b.radius );
		for ( const auto& r : roofs )
			plane( r.origin, r.u, r.v, r.rise, r.triangle );
	}
	weather::Exposure exposure( V3 feet ) const;
	// Advance the support probe once per tick, after horizontal collision.
	// Use the last floor Z in cm even when the root is airborne.
	float landingFloor( V3 previousSupport, V2 newXY ) const;
	// Radius zero is the acoustic point sample, positive is the capsule.
	float ceiling( V3 feet, float radius = 0 ) const;
	V3 travelCamera( V3 pivot, V3 desired ) const;
	V3 camera( V3 aim, V3 desired ) const { return camera( aim, desired, cameraClearanceCm ); }
	V3 camera( V3 aim, V3 desired, float clearance ) const;
	static const char* district( V3 pos );

private:
	friend struct Mason;
	weather::Timeline timeline;
	// Takes own a copy so streaming the live city cannot change a recorded window.
	std::optional<Clerestory> windowLoaded;
	float cameraClearanceCm = 10.f;
	float travelHeightCm = standingTravelCm;
	float bellStrength = bellWindow.strength, choirStrength = choirWindow.strength;
	struct Solid {
		V3 low;
		V4 high; // XYZ bounds. W is the attached lamp's height in cm, or zero.
		float clip( V3 aim, V3 ray, float clearance, float far ) const;
		bool supports( V3 lamp ) const {
			return high.w != 0.f && high.w == lamp.z && simd_all( low.xy + high.xy == 2.f * lamp.xy );
		}
	};
	static_assert( sizeof( Solid ) == 2 * sizeof( V3 ) );

	// Local roof plane projected onto two independent horizontal axes.
	// Thin rain screens are open underneath, even when not walking solids.
	struct Canopy {
		V3 origin;
		V2 u, v, rise;
		bool triangle = false;
		bool above( V3 p ) const {
			const V3 d = p - origin;
			const V2 st{ simd_dot( d.xy, u ), simd_dot( d.xy, v ) };
			return simd_all( st >= 0.f ) && simd_all( st <= 1.f ) && ( !triangle || st.x + st.y <= 1.f ) &&
				   d.z < simd_dot( st, rise );
		}
	};
	struct Shelter {
		V2 low, high;
		float threshold, radius;
		bool above( V3 p ) const {
			if ( p.z >= threshold )
				return false;
			const auto delta = p.xy - simd_clamp( p.xy, low, high );
			const float d2 = simd_length_squared( delta );
			return d2 == 0 || d2 < radius * radius;
		}
	};
	static constexpr Shelter gate{ { -1093, -465 }, { -667, 465 }, 458, 0 };
	std::vector<Shelter> shelters;
	std::vector<uint32_t> shelterOffsets, shelterIds;
	void indexShelters();
	bool covered( V3 p ) const;
	struct BoundaryPage {
		static constexpr unsigned indexBits = 24, indexMask = ( 1u << indexBits ) - 1;
		static_assert( capacity <= ( 1u << ( 32 - indexBits ) ) );
		StaticTile first;
		int width, height;
		// One range per resident metre, then packed slot and boundary index.
		std::vector<uint32_t> words;
	};
	std::shared_ptr<const BoundaryPage> boundaryPage;
	struct GuardEntry {
		V3 low, high, origin;
	};
	struct WallIndex {
		physics::StaticQBVH4 opaqueWalls;
		physics::StaticQBVH4 treads;
		physics::StaticQBVH4 allWalls;
		std::vector<GuardEntry> guardList;
		physics::StaticQBVH4 guards;
	};
	std::shared_ptr<const WallIndex> wallIndex;
	void indexBoundaries();
	void indexWalls();
	void indexDrips();
	struct Record {
		std::vector<Canopy> roofs;
		Parcel parcel{};
		uint32_t lightBegin = 0;
		std::vector<Solid> walls, treads, exclusions, guards;
		std::vector<Boundary> bounds;
		struct Pitch {
			V3 bottom, edge, uphill;
			uint32_t id;
			// Physical spill edge in world centimetres. Independent of the
			// sloping plan used to collect water.
			V3 lipA, lipB;
			uint32_t waterBoundary = UINT32_MAX;
			V3 tangent{};
		};
		std::vector<Pitch> catchments;
		std::vector<Drip> drips;
		std::vector<Fall> falls;
		std::vector<Outlet> outlets;
		StormPort relief{};
		Mesh lifted;
		std::vector<WaterEdge> waterEdges;
		std::vector<Hinge> hinges;
		uint32_t wallBegin = 0;
		// Parallel to authored solids. Navigation-only scissors and
		// guards are never admissible materials for an impact.
		std::vector<uint32_t> wallSurface;
		std::vector<Flight> flights;
		std::vector<TravelSurface> sites;
		std::vector<const Fixture*> fixtures;
		std::vector<fixture::Placement> placement;
		std::vector<V4> lights;
		bool valid = false;
	};
	static Cell locate( V3 centre );
	void select( Cell cell );
	struct PageBuild {
		Parcel* parcel = nullptr;
		Mesh mesh;
	};
	void generate( std::span<PageBuild> pages );
	void build( Parcel& p, Mesh& scratch );
	void commit( Cell cell );

	Cell current{ 10000, 10000 };
	std::vector<Parcel> active, pending;
	std::vector<Record> cache;
	std::vector<Canopy> roofs;
	std::vector<Flight> flights;
	std::vector<TravelSurface> sites;
	std::vector<Solid> walls, treads;
	size_t opaqueWalls = 0; // movement-only exclusions and rails follow the light blockers
};

inline V3 City::travel( V3 from, V3 to, float radius, float height ) const {
	std::nullptr_t off = nullptr;
	return measuredTravel( from, to, radius, height, off );
}
inline V3 City::measuredTravel( V3 from, V3 to, float radius, float height, auto& trace ) const {
	constexpr bool observed = !std::is_same_v<std::nullptr_t, std::remove_cvref_t<decltype( trace )>>;
	constexpr float xLimit = width * .5f, yLimit = depth * .5f, rise = stairRiseCm;
	// Sweep each axis separately for sliding. The other axis uses the
	// capsule's round profile so a doorway has no invisible square shoulders.
	V3 result = from;
	for ( int axis = 0; axis < 2; axis++ ) {
		int perp = 1 - axis;
		float a = from[axis], b = to[axis], limit = ( axis == 0 ? xLimit : yLimit ) - radius;
		b = std::clamp( b, -limit, limit );
		if ( a == b )
			continue;
		const Solid* physical = nullptr;
		bool multiple = false;
		const float intended = b;
		auto testWall = [&]( const Solid& wall ) {
			if ( from.z + height <= wall.low.z || from.z + rise >= wall.high.z )
				return;
			float gap = std::max( wall.low[perp] - result[perp], result[perp] - wall.high[perp] );
			if ( gap >= radius )
				return;
			float reach = gap <= 0 ? radius : std::sqrt( radius * radius - gap * gap );
			float lo = wall.low[axis] - reach, hi = wall.high[axis] + reach;
			const float old = b;
			if ( b > a && a <= lo + .001f )
				b = std::min( b, lo );
			if ( b < a && a >= hi - .001f )
				b = std::max( b, hi );
			if constexpr ( observed ) {
				if ( b != old ) {
					physical = gap < 0.f ? &wall : nullptr;
					multiple = false;
				} else if ( physical && ( intended > a ? lo : hi ) == b ) {
					multiple = true;
				}
			}
		};
		if ( wallIndex ) {
			V3 qLo{}, qHi{};
			qLo[axis] = std::min( a, b ) - radius - .002f;
			qHi[axis] = std::max( a, b ) + radius + .002f;
			qLo[perp] = result[perp] - radius;
			qHi[perp] = result[perp] + radius;
			qLo.z = from.z + rise;
			qHi.z = from.z + height;
			if constexpr ( observed ) {
				uint32_t stackHits[64];
				size_t hitCount = 0;
				std::vector<uint32_t> overflow;
				wallIndex->allWalls.queryBox( qLo, qHi, ~0u, [&]( const physics::BroadphaseBody& hit ) {
					if ( hitCount < 64 )
						stackHits[hitCount++] = hit.userIndex;
					else {
						if ( overflow.empty() ) {
							overflow.reserve( 128 );
							overflow.insert( overflow.end(), stackHits, stackHits + 64 );
						}
						overflow.push_back( hit.userIndex );
					}
				} );
				if ( overflow.empty() ) {
					if ( hitCount > 1 )
						std::sort( stackHits, stackHits + hitCount );
					for ( size_t k = 0; k < hitCount; ++k )
						testWall( walls[stackHits[k]] );
				} else {
					std::sort( overflow.begin(), overflow.end() );
					for ( uint32_t idx : overflow )
						testWall( walls[idx] );
				}
			} else {
				wallIndex->allWalls.queryBox( qLo, qHi, ~0u, [&]( const physics::BroadphaseBody& hit ) {
					testWall( walls[hit.userIndex] );
				} );
			}
		} else {
			for ( const auto& wall : walls )
				testWall( wall );
		}
		// Ordinary walking stops at an open high edge. Deliberate
		// lowering uses the active lip and takes over both axes.
		V3 candidate = result;
		candidate[axis] = b;
		if ( from.z > 0 && !sites.empty() && floor( candidate ) < from.z - rise ) {
			const auto leaves = [&]( const TravelSurface& site ) {
				if ( site.form == TravelSurface::Form::Cap || site.origin.z != from.z )
					return false;
				const float x = site.along( result ), y = std::abs( site.across( result ) );
				const float edge = site.form == TravelSurface::Form::Ladder ? site.depth : 0.f;
				if ( x < edge || y > site.halfWidth )
					return false;
				if ( site.along( candidate ) < edge )
					return true;
				return site.form == TravelSurface::Form::Lip && x <= site.depth &&
					   std::abs( site.across( candidate ) ) > site.halfWidth;
			};
			if ( std::any_of( sites.begin(), sites.end(), leaves ) )
				continue;
		}
		if constexpr ( observed ) {
			if ( physical && !multiple && intended == to[axis] &&
				 ( intended > a ? ( a <= b && b < intended ) : ( a >= b && b > intended ) ) ) {
				const auto address = size_t( physical - walls.data() );
				for ( const Parcel& p : active ) {
					const auto& rec = cache.at( p.slot );
					if ( address < rec.wallBegin || address - rec.wallBegin >= rec.walls.size() )
						continue;
					const uint32_t raw = rec.wallSurface.at( address - rec.wallBegin );
					if ( raw != UINT32_MAX && raw < rec.bounds.size() &&
						 rec.bounds[raw].matter != Matter::Water ) {
						V3 normal{};
						normal[axis] = intended > a ? -1.f : 1.f;
						trace.hit( axis, p, raw, rec.bounds[raw].matter, physical->low, physical->high.xyz,
								   normal, radius, height );
					}
					break;
				}
			}
		}
		result[axis] = b;
	}
	result.z = to.z;
	return result;
}
} // namespace orra

namespace game::orra::city {

struct CityConfig {
	float parcelSizeCm = 5000.f;
	uint32_t parcelCacheCapacity = 242u;
	float standingTravelCm = 165.f;
	float shelterFloorCm = -80.f;
	float reachDatumCm = -57.f;
	float reachCopingCm = 13.f;
	float cameraClearanceCm = 10.f;
	float stairRiseStepCm = 16.f;
	::engine::core::ConfigVec3 bellWindowSillCm{ 1340.f, 1170.f, 485.f };
	float bellWindowRadiusCm = 92.f;
	float bellWindowHeightCm = 343.f;
	float bellWindowStrength = 1.f;
	int32_t choirParcelX = 39;
	int32_t choirParcelY = 69;
	float choirWindowStrength = 0.30f;

	[[nodiscard]] static ::engine::core::ConfigResult<CityConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		CityConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.parcelSizeCm = r.requireFloat( "parcel_size_cm", 500.f, 50000.f );
		cfg.parcelCacheCapacity = r.requireUint( "parcel_cache_capacity", 16u, 4096u );
		cfg.standingTravelCm = r.requireFloat( "standing_travel_cm", 50.f, 300.f );
		cfg.shelterFloorCm = r.requireFloat( "shelter_floor_cm", -2000.f, 500.f );
		cfg.reachDatumCm = r.requireFloat( "reach_datum_cm", -500.f, 500.f );
		cfg.reachCopingCm = r.requireFloat( "reach_coping_cm", -200.f, 500.f );
		cfg.cameraClearanceCm = r.requireFloat( "camera_clearance_cm", 1.f, 200.f );
		cfg.stairRiseStepCm = r.requireFloat( "stair_rise_step_cm", 4.f, 60.f );
		cfg.bellWindowSillCm = r.requireVec3( "bell_window_sill_cm", -50000.f, 50000.f );
		cfg.bellWindowRadiusCm = r.requireFloat( "bell_window_radius_cm", 10.f, 500.f );
		cfg.bellWindowHeightCm = r.requireFloat( "bell_window_height_cm", 20.f, 2000.f );
		cfg.bellWindowStrength = r.requireFloat( "bell_window_strength", 0.f, 10.f );
		cfg.choirParcelX = r.requireInt( "choir_parcel_x", -256, 256 );
		cfg.choirParcelY = r.requireInt( "choir_parcel_y", -256, 256 );
		cfg.choirWindowStrength = r.requireFloat( "choir_window_strength", 0.f, 10.f );
		// These fields describe the authored layout or an address shared by the
		// static kit, contact index, lighting, shelter atlas and shader tables.
		// A session cannot reinterpret the same packed assets in different units.
		using ::orra::City;
		auto layout = [&]( bool matches, const char* key ) {
			if ( !matches )
				r.fail( ::engine::core::ConfigErrorCode::RangeViolation, key,
						"Field disagrees with the installed city geometry or shared page layout" );
		};
		layout( cfg.parcelSizeCm == City::block, "parcel_size_cm" );
		layout( cfg.parcelCacheCapacity == City::capacity, "parcel_cache_capacity" );
		layout( cfg.shelterFloorCm == City::shelterFloorCm, "shelter_floor_cm" );
		layout( cfg.reachDatumCm == City::Reach::datumCm, "reach_datum_cm" );
		layout( cfg.reachCopingCm == City::Reach::copingCm, "reach_coping_cm" );
		layout( cfg.stairRiseStepCm == City::stairRiseCm, "stair_rise_step_cm" );
		const auto sill = City::bellWindow.sill;
		layout( cfg.bellWindowSillCm.x == sill.x && cfg.bellWindowSillCm.y == sill.y &&
					cfg.bellWindowSillCm.z == sill.z,
				"bell_window_sill_cm" );
		layout( cfg.bellWindowRadiusCm == City::bellWindow.radius, "bell_window_radius_cm" );
		layout( cfg.bellWindowHeightCm == City::bellWindow.height, "bell_window_height_cm" );
		layout( cfg.choirParcelX == City::choirX, "choir_parcel_x" );
		layout( cfg.choirParcelY == City::choirY, "choir_parcel_y" );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<CityConfig>( std::move( status ).error() );
		return ::engine::core::configOk<CityConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const CityConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<CityConfig>( "City/City" );
	}
};

} // namespace game::orra::city
