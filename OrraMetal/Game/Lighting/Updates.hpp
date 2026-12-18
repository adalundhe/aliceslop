#pragma once
#include "Game/Runtime/LightGrid.hpp"
#include "Game/City/City.hpp"
#include "Game/Visibility/Skyline.hpp"
#include "Game/Visibility/Occlusion.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <optional>

namespace orra::lighting {
// A district owns one immutable ordered list of emitters. Publishing a new
// district constructs a fresh selection. Returning to the retained district
// restores its selection with the same ordinal-to-buffer correspondence.
class Receiver {
	V3 local{};
	std::optional<LampPair> selected;

public:
	uint64_t changes = 0;
	void invalidate() { selected.reset(); }
	const LampPair& bind( std::span<const V4> lamps, V3 origin, V3 p,
						  std::span<const fixture::Placement> placements = {} ) {
		if ( !selected || !simd_equal( local, p ) ) {
			selected.emplace( lamps, origin, p, placements );
			local = p;
			++changes;
		}
		return *selected;
	}
};

// The camera and each emitter see different surfaces. A publication event
// changes mesh identity, order or origin. Empty and disabled projections
// need no work. Never retain a Batch or mutable engine pointer in a plan.
enum class LightView : unsigned { Primary, Opposed, Sky, NearSky, Window, NearWindow, Storm, Camera, Count };
inline constexpr size_t viewCount = unsigned( LightView::Count );
struct Projection {
	M4 clip{};
	bool active = false;
	V3 eye{};
	V2 pixels{};
	float nearCm = 0.f;
	float waterCm = 0.f;
};
using Projections = std::array<Projection, viewCount>;
class Views {
	static constexpr size_t capacity = City::capacity / 2;
	static constexpr size_t chunk = 12;
	static constexpr size_t maxSlices = ( capacity + chunk - 1 ) / chunk;
	// Align each 12-parcel worker slice to Apple Silicon's 128-byte cache line
	// so parallel visibility workers never false-share adjacent slice edges.
	struct alignas( jobs::cacheLine ) Slice {
		std::array<RenderTiles::Plan, chunk> items{};
	};
	struct Packet {
		std::array<Slice, maxSlices> slices{};
		SkylineMask far{};
		RenderTiles::Plan& at( size_t i ) noexcept { return slices[i / chunk].items[i % chunk]; }
		const RenderTiles::Plan& at( size_t i ) const noexcept { return slices[i / chunk].items[i % chunk]; }
	};
	struct Slot {
		std::array<Packet, 2> packets{};
		Projection request{};
		V3 origin{};
		uint64_t generation = 0, builds = 0, uses = 0;
		bool valid = false, all = false;
		unsigned front = 0;
		bool matches( const Projection& projection, uint64_t district, bool unculled, V3 base ) const {
			if ( !simd_equal( origin, base ) || !simd_equal( request.eye, projection.eye ) ||
				 !simd_equal( request.pixels, projection.pixels ) || request.nearCm != projection.nearCm ||
				 request.waterCm < projection.waterCm )
				return false;
			if ( !valid || generation != district || all != unculled )
				return false;
			for ( int i = 0; i < 4; ++i )
				if ( !simd_equal( request.clip.columns[i], projection.clip.columns[i] ) )
					return false;
			return true;
		}
	};
	std::array<Slot, viewCount> slots{};
	std::array<bool, viewCount> active{};

public:
	uint64_t batches = 0, chunks = 0, testedViews = 0, maskedViews = 0;
	uint64_t builds( LightView id ) const { return slots.at( unsigned( id ) ).builds; }
	uint64_t uses( LightView id ) const { return slots.at( unsigned( id ) ).uses; }
	template <class Batches, class Tiles, class Distant>
	bool prepare( const Projections& requests, uint64_t district, bool all,
				  std::span<const City::Parcel> parcels, V3 origin, const Batches& batches, const Tiles& tiles,
				  const Distant& skyline, jobs::StopToken stop = {} ) {
		for ( const auto& request : requests )
			if ( request.active && !( request.waterCm >= 0.f && std::isfinite( request.waterCm ) ) )
				throw std::invalid_argument( "Unbounded projected water" );
		if ( parcels.size() > capacity )
			throw std::length_error( "Unbounded visibility district" );
		std::array<unsigned, viewCount> changed{};
		size_t n = 0;
		for ( unsigned i = 0; i < requests.size(); ++i )
			if ( requests[i].active && !slots[i].matches( requests[i], district, all, origin ) )
				changed[n++] = i;
		// Build cones once for a changed camera. Only immutable panels in
		// *this* publication can certify rejection. Lights and off-screen ray
		// intersections always use their own view of the district.
		constexpr auto cameraId = unsigned( LightView::Camera );
		const auto& r = requests[cameraId];
		const bool changedEye =
			std::find( changed.begin(), changed.begin() + n, cameraId ) != changed.begin() + n;
		const auto camera = [&]() -> std::optional<OccludedView> {
			if constexpr ( requires { tiles.panels( size_t{} ); } ) {
				if ( !changedEye || all || r.nearCm <= 0.f )
					return {};
				OccludedView query( r.clip, r.eye, r.pixels, r.nearCm );
				for ( const auto& p : parcels ) {
					if ( p.lod >= 2 || !batches.at( p.slot ).count )
						continue;
					const auto& panels = tiles.panels( p.slot );
					const auto shift = p.origin - origin;
					if ( panels.size() && query.frustum().intersects( p.low + shift, p.high + shift ) )
						query.consider( panels, shift );
				}
				if ( query.size() )
					return query;
			}
			return {};
		}();
		const size_t slices = ( parcels.size() + chunk - 1 ) / chunk + 1;
		// Workers read published immutable scene pages. The last slice of
		// each projection tests the far pages. No shader encoding, dynamic
		// objects or mutation of the visible front packet on these workers.
		const size_t totalWork = n * slices;
		if ( totalWork > 0 ) {
			auto runTask = [&]( size_t work ) {
				const unsigned id = changed[work / slices];
				const size_t part = work % slices;
				auto& out = slots[id].packets[slots[id].front ^ 1];
				auto test = [&]( const auto& frustum ) {
					if ( part + 1 == slices ) {
						out.far = skyline.visible( frustum, origin, all );
						return;
					}
					const auto end = std::min( parcels.size(), ( part + 1 ) * chunk );
					for ( size_t i = part * chunk; i < end; ++i ) {
						const auto& parcel = parcels[i];
						const auto count = batches.at( parcel.slot ).count;
						const V3 shift = parcel.origin - origin;
						if ( !count ) {
							out.at( i ) = {};
							continue;
						}
						const auto& page = tiles.at( parcel.slot );
						const float bound = requests[id].waterCm;
						const V3 pad = page.excursion( bound );
						out.at( i ) =
							!all && !frustum.intersects( parcel.low - pad + shift, parcel.high + pad + shift )
								? RenderTiles::Plan{}
								: page.plan( frustum, shift, all, count, bound );
					}
				};
				if ( id == cameraId && camera )
					test( *camera );
				else
					test( Visibility( requests[id].clip ) );
			};
			if ( stop.stopped() )
				return false;
			std::atomic<bool> cancelled{ false };
			std::atomic<size_t> nextWork{ 0 };
			const uint32_t nw =
				uint32_t( std::min<size_t>( size_t( engine::core::allCoreTeam().maxThreads() ), totalWork ) );
			engine::core::allCoreTeam().run( nw, [&]( uint32_t, uint32_t ) {
				for ( ;; ) {
					if ( stop.stopped() ) {
						cancelled.store( true, std::memory_order_relaxed );
						break;
					}
					const size_t work = nextWork.fetch_add( 1u, std::memory_order_relaxed );
					if ( work >= totalWork )
						break;
					runTask( work );
				}
			} );
			if ( cancelled.load( std::memory_order_relaxed ) || stop.stopped() )
				return false;
		}
		// Either publish every changed projection at the barrier, or keep
		// the entire previous view set. Draw order is independent of workers.
		for ( size_t i = 0; i < n; ++i ) {
			auto& s = slots[changed[i]];
			s.front ^= 1;
			s.request = requests[changed[i]];
			s.origin = origin;
			s.generation = district;
			s.all = all;
			s.valid = true;
			++s.builds;
		}
		for ( size_t i = 0; i < active.size(); ++i )
			active[i] = requests[i].active;
		testedViews += changedEye;
		maskedViews += camera.has_value();
		batchesCompleted( n, slices );
		return true;
	}
	template <class Batches, class Distant, class Draw>
	void submit( LightView id, uint64_t district, std::span<const City::Parcel> parcels, V3 origin,
				 const Batches& batches, const Distant& skyline, Draw&& draw ) {
		auto& slot = slots.at( unsigned( id ) );
		if ( !active[unsigned( id )] || !slot.valid || slot.generation != district ||
			 !simd_equal( slot.origin, origin ) || parcels.size() > capacity )
			throw std::logic_error( "Unpublished visibility request" );
		++slot.uses;
		const auto& packet = slot.packets[slot.front];
		for ( size_t i = 0; i < parcels.size(); ++i ) {
			const auto& p = parcels[i];
			for ( auto range : packet.at( i ) ) {
				if constexpr ( requires {
								   draw( batches[p.slot], p.origin - origin, range.first, range.count, &p );
							   } )
					draw( batches[p.slot], p.origin - origin, range.first, range.count, &p );
				else
					draw( batches[p.slot], p.origin - origin, range.first, range.count );
			}
		}
		skyline.emit( packet.far, origin, draw );
	}

private:
	void batchesCompleted( size_t n, size_t slices ) {
		batches += unsigned( n != 0 );
		chunks += n * slices;
	}
};
} // namespace orra::lighting
