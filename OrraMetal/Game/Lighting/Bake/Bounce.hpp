#pragma once
#include "Game/Lighting/Bake/Visibility.hpp"
#include "Game/Lighting/FixturePalette.hpp"
#include "Game/Lighting/Bake/Angular.hpp"
#include "Game/Lighting/Bake/Traces.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <bit>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <utility>
#if defined( __ARM_NEON )
#include <arm_neon.h>
#endif

namespace orra::bake {
static_assert( int( City::block ) % ( 2 * PitchCm ) == 0 );
static_assert( Height % 2 == 0 );

// The parcel cache mirrors City slots. Retaining immutable packets instead
// of a second copy of each mesh lets two districts share the same work.
struct Prepared {
	Volume field;
	std::vector<uint32_t> visibility;
	static Prepared dynamicOnly() { return { Volume( 1, Texel{} ), { 0u } }; }
};
// Borrowed only for the solve. A parcel can use local one-based mesh
// tags even when streaming gives it different global lamp ordinals.
struct Sources {
	struct Range {
		uint32_t first = 0, count = 0;
	};
	const fixture::Palette& optical;
	std::span<const fixture::Placement> placement;
	std::span<const Range> parcels;
	unsigned ordinal( unsigned slot, unsigned local ) const {
		if ( slot >= parcels.size() )
			throw std::invalid_argument( "Missing parcel fixture range" );
		const auto [first, count] = parcels[slot];
		if ( !local || local > count || first > optical.count() || count > optical.count() - first )
			throw std::invalid_argument( "Glass source outside its parcel" );
		return first + local - 1;
	}
};
class Cache {
public:
	void capture( const City::Parcel& p, const Mesh& mesh ) { capture( p, mesh, false ); }
	void captureGeometry( const City::Parcel& p, const Mesh& mesh ) { capture( p, mesh, true ); }

private:
	void capture( const City::Parcel& p, const Mesh& mesh, bool geometryOnly ) {
		auto& slot = parcels.at( p.slot );
		if ( p.lod >= 2 ) {
			slot.reset();
			return;
		}
		if ( !aligned( p.origin ) || !simd_all( p.low <= p.high ) ||
			 ( mesh.vertices.empty() && ( !simd_all( p.low == 0.f ) || !simd_all( p.high == 0.f ) ) ) ||
			 mesh.indices.size() % 3 || mesh.vertices.empty() != mesh.indices.empty() )
			throw std::invalid_argument( "Incomplete static lighting mesh" );
		auto packet = std::make_shared<Packet>();
		packet->parcel = p;
		packet->geometryOnly = geometryOnly;
		const size_t nIdx = mesh.indices.size();
		const size_t vCount = mesh.vertices.size();
		const uint32_t* idxPtr = mesh.indices.data();
		const Vertex* vPtr = mesh.vertices.data();
		uint32_t maxIdx = 0u;
		size_t vi = 0;
#if defined( __ARM_NEON )
		uint32x4_t vMax = vdupq_n_u32( 0u );
		for ( ; vi + 4 <= nIdx; vi += 4 )
			vMax = vmaxq_u32( vMax, vld1q_u32( idxPtr + vi ) );
		maxIdx = vmaxvq_u32( vMax );
#endif
		for ( ; vi < nIdx; ++vi )
			maxIdx = std::max( maxIdx, idxPtr[vi] );
		if ( nIdx > 0 && maxIdx >= vCount )
			throw std::out_of_range( "Static lighting index outside vertex buffer" );

		// Pre-reserve compact output buffers to avoid geometric vector reallocations;
		// per-parcel capture is lightweight (~0.1 ms), so avoid inner thread-pool dispatch overhead.
		packet->panels.reserve( nIdx / 12u );
		packet->faces.reserve( nIdx / 16u );
		for ( size_t i = 0; i < nIdx; i += 3 ) {
			const uint32_t* tri = idxPtr + i;
			if ( i + 6 <= nIdx && tri[0] == tri[3] && tri[2] == tri[4] &&
				 transfer::Panel::capture( packet->panels, vPtr[tri[0]], vPtr[tri[1]], vPtr[tri[2]],
										   vPtr[tri[5]] ) ) {
				i += 3;
				continue;
			}
			rasterize( *packet, vPtr[tri[0]], vPtr[tri[1]], vPtr[tri[2]] );
		}
		// These packets are immutable once published. Avoid retaining large
		// allocations left by geometric vector growth on dense parcels.
		if ( packet->faces.capacity() > packet->faces.size() + packet->faces.size() / 4 )
			packet->faces.shrink_to_fit();
		if ( packet->panels.capacity() > packet->panels.size() + packet->panels.size() / 4 )
			packet->panels.shrink_to_fit();
		slot = std::move( packet );
	}

public:
	void release( size_t slot ) { parcels.at( slot ).reset(); }
	// Capacity in bytes of the compact geometry held by these City slots.
	// A copied cache can share some or all of this storage.
	size_t faceBytes() const {
		size_t total = 0;
		for ( const auto& entry : parcels )
			if ( entry ) {
				total += entry->panels.capacity() * sizeof( transfer::Panel ) +
						 entry->faces.capacity() * sizeof( Face ) + entry->panes.capacity() * sizeof( Pane );
				for ( const auto& pane : entry->panes )
					total += pane.patches.capacity() * sizeof( Pane::Patch );
			}
		return total;
	}

	// Scratch geometry is borrowed only until the visitor returns.
	// In dynamic mode we need no pane associations, lamps, atlas or bounce solve.
	template <class Visit> void withGeometry( const City& city, V3 origin, Visit&& visit ) const {
		transfer::Geometry geometry;
		collect( city.parcels(), origin, geometry, []( const Packet&, V3 ) {} );
		visit( std::as_const( geometry ) );
	}

	Prepared prepareLight( const City& city, V3 origin, const Atlas* atlas = nullptr ) const {
		return prepareLight( city, origin, atlas, []( const transfer::Geometry& ) {} );
	}
	template <class Visit>
	Prepared prepareLight( const City& city, V3 origin, const Atlas* atlas, Visit&& visit,
						   transfer::Coverage coverage = transfer::Coverage::Radiance ) const {
		const auto scene = prepare( city, origin );
		Prepared result = resolve( scene, origin, atlas, coverage );
		visit( static_cast<const transfer::Geometry&>( scene ) );
		return result;
	}

	// Explicit synthetic inputs can use the neutral calibration. All
	// City entry points supply a complete catalog-backed palette.
	Prepared prepareLight( std::span<const City::Parcel> active, std::span<const V4> lights, V3 origin,
						   const Atlas* atlas = nullptr, const City::Clerestory* projector = nullptr,
						   const Sources* binding = nullptr ) const {
		return resolve( prepare( active, lights, origin, projector, binding ), origin, atlas );
	}
	Volume build( const City& city, V3 origin, const Atlas* atlas = nullptr ) const {
		return read( prepare( city, origin ), origin, atlas );
	}
	Volume build( std::span<const City::Parcel> active, std::span<const V4> lights, V3 origin,
				  const Atlas* atlas = nullptr, const City::Clerestory* projector = nullptr,
				  const Sources* binding = nullptr ) const {
		return read( prepare( active, lights, origin, projector, binding ), origin, atlas );
	}

private:
	// A closed face separates two air cells. A thin slab need not fill an
	// entire cell to stop a ray in either direction. Only its diffuse
	// reflectance enters the secondary path, including ORR1's baked tint.
	struct Face {
		int8_t x, y, z;
		uint8_t axis;
		uint32_t paint;
	};
	static_assert( sizeof( Face ) == 8 );
	struct Packet {
		City::Parcel parcel;
		std::vector<Face> faces;
		std::vector<transfer::Panel> panels;
		std::vector<Pane> panes;
		uint32_t lastLight = 0;
		bool geometryOnly = false;
	};
	std::array<std::shared_ptr<const Packet>, City::capacity> parcels{};
	using Cell = transfer::Cell;
	static constexpr int stride[3]{ 1, Width, Width* Width };
	static constexpr V3 centre{ Width / 2, Width / 2, Height / 2 };
	static constexpr int count = Width * Width * Height;
	static int index( int x, int y, int z ) { return x + Width * ( y + Width * z ); }
	static bool aligned( V3 p ) {
		return simd_all( simd_abs( p ) <= V3{ City::width, City::depth, 0 } ) && !fmodf( p.x, PitchCm ) &&
			   !fmodf( p.y, PitchCm );
	}
	static bool inside( V3 p ) { return simd_all( p >= 0.f ) && simd_all( p < centre * 2.f ); }

	friend void publish( const std::filesystem::path&, std::span<const V3> );
	static constexpr int liveSamples = 192;
	static constexpr float secondaryReach = 8.f;
	static constexpr float unitFlux = std::numbers::pi_v<float> * GasPower / ( PitchCm * PitchCm );
	static constexpr V3 luminance{ .2126f, .7152f, .0722f };
	static constexpr unsigned noOwner = ~0u;
	struct Emitter {
		V3 position; // Local fixture or parcel origin in cells.
		float gain;
		const Pane* pane = nullptr;
		bool direct = false;
		unsigned owner = noOwner;
		float linkedPower = 0.f;
		V3 tint = GasColour;
		Uuid profile{};
		transfer::Angular angular{};
		V2 hemispheres{ 1, 1 };
	};
	struct Scene : transfer::Geometry {
		std::vector<Emitter> sources;
	};
	static Volume read( const Scene& scene, V3 origin, const Atlas* atlas,
						transfer::Visibility* view = nullptr ) {
		if ( atlas ) {
			const auto site = Atlas::site( origin );
			const auto found = atlas->entries.find( site );
			if ( found != atlas->entries.end() ) {
				const auto& record = found->second;
				if ( signature( scene, site ) != record.source )
					throw std::runtime_error( "Stale lighting atlas at metre anchor " +
											  std::to_string( site[0] ) + ", " + std::to_string( site[1] ) );
				if ( !record.field.empty() )
					return record.field;
				auto field = solve<liveSamples>( scene, view );
				atlas->copyNeighbours( site, field );
				return field;
			}
		}
		return solve<liveSamples>( scene, view );
	}

	// Hash only inputs to this transfer function. The packed walls are
	// the actual occlusion and reflectance data used by both ray legs.
	// Skip SIMD padding, pointer values, cache slots and distant lights.
	static Atlas::Digest signature( const Scene& scene, Atlas::Site site ) {
		static_assert( sizeof( Cell ) == 4 * sizeof( uint32_t ) && sizeof( V4 ) == 4 * sizeof( float ) );
		Atlas::Hash hash;
		constexpr uint32_t model[]{ Atlas::version, Width,		 Height,		PitchCm,
									LightReachCm,	liveSamples, Atlas::samples };
		constexpr float ranges[]{ GasPower,		  GasSoftCm2,		GasFadeStart,	GasHeightStartCm,
								  GasHeightEndCm, GasBoostStartCm2, GasBoostEndCm2, GasFarGain,
								  GasBoost,		  BulbThreshold,	LeadHalfWidth,	LeadOpacity,
								  ConvectionMean, GritMean,			secondaryReach };
		hash.add( model, sizeof model );
		for ( const auto& schema : { resources::Fixture::schema, resources::LightRole::schema } )
			hash.add( schema.bytes.data(), schema.bytes.size() );
		hash.add( &GasColour, 3 * sizeof( float ) );
		hash.add( ranges, sizeof ranges );
		hash.add( scene.cells.data(), scene.cells.size() * sizeof( Cell ) );
		uint32_t panels = uint32_t( scene.panels.size() );
		hash.add( &panels, sizeof panels );
		if ( panels )
			hash.add( scene.panels.data(), scene.panels.size() * sizeof( transfer::Panel ) );
		for ( const auto& source : scene.sources ) {
			const auto location = simd_make_float4( source.position, source.gain );
			hash.add( &location, sizeof location );
			hash.add( source.profile.bytes.data(), source.profile.bytes.size() );
			hash.add( &source.tint, 3 * sizeof( float ) );
			hash.add( &source.angular.axis, 3 * sizeof( float ) );
			hash.add( &source.angular.beam.fraction, sizeof( float ) );
			hash.add( &source.angular.beam.power, sizeof( unsigned ) );
			if ( source.profile ) {
				const auto& role = fixture::design( source.angular.role ).uuid.bytes;
				hash.add( role.data(), role.size() );
			}
			const uint32_t kind[]{ source.direct ? 1u : 0u,
								   source.pane ? uint32_t( source.pane->axis + 1 ) : 0u,
								   source.pane ? uint32_t( source.pane->patches.size() ) : 0u };
			hash.add( kind, sizeof kind );
			if ( source.pane )
				hash.add( source.pane->patches.data(), source.pane->patches.size() * sizeof( Pane::Patch ) );
		}
		return Atlas::signature( site, hash.finish() );
	}
	static bool illuminates( V4 lamp, V3 origin ) {
		if ( !std::isfinite( simd_reduce_add( lamp ) ) || lamp.w < 0.f )
			throw std::invalid_argument( "Invalid static light" );
		return lamp.w > 0.f && inside( ( lamp.xyz - origin ) / PitchCm + centre );
	}
	static Prepared resolve( const Scene& scene, V3 origin, const Atlas* atlas,
							 transfer::Coverage coverage = transfer::Coverage::Radiance ) {
		Prepared result;
		transfer::Visibility view( scene );
		result.field = read( scene, origin, atlas, &view );
		result.visibility = view.build( result.field, coverage );
		return result;
	}
	template <class Consume>
	void collect( std::span<const City::Parcel> active, V3 origin, transfer::Geometry& scene,
				  Consume&& consume ) const {
		if ( !aligned( origin ) )
			throw std::invalid_argument( "Unaligned static lighting origin" );
		scene.panels.reserve( 6144 );
		scene.links.reserve( 3 * count / 4 );

		for ( const auto& p : active ) {
			if ( p.lod >= 2 )
				continue;
			const auto& packet = parcels.at( p.slot );
			if ( !packet || packet->parcel.x != p.x || packet->parcel.y != p.y || packet->parcel.lod != p.lod ||
				 !simd_all( packet->parcel.origin == p.origin ) )
				throw std::logic_error( "Missing static lighting parcel" );
			const V3 base = ( p.origin - origin ) / PitchCm + centre;
			// One parcel can straddle either side of the origin. Skip
			// cached geometry outside the local field without touching
			// the packet's faces. The one-cell guard retains edge faces.
			if ( simd_any( base + p.high / PitchCm < -1.f ) ||
				 simd_any( base + p.low / PitchCm > centre * 2.f + 1.f ) )
				continue;
			for ( const auto& face : packet->faces ) {
				const int x = int( base.x ) + face.x, y = int( base.y ) + face.y, z = int( base.z ) + face.z;
				if ( unsigned( x ) >= Width || unsigned( y ) >= Width || unsigned( z ) >= Height )
					continue;
				scene.raster( index( x, y, z ), face.axis, face.paint );
			}
			for ( const auto& panel : packet->panels )
				scene.append( panel, base );

			consume( *packet, base );
		}
	}
	// Tagged groups can span several planes or apertures. Share the
	// existing budget over their luminous patches before tracing even
	// one path. A nearby untagged window keeps its own emission.
	static void distribute( Scene& scene, size_t lamps ) {
		for ( size_t i = 0; i < lamps; ++i ) {
			auto& lamp = scene.sources[i];
			if ( lamp.linkedPower > 0.f )
				lamp.gain = fixture::luminance( lamp.tint ) * unitFlux * lamp.gain / lamp.linkedPower;
		}
		size_t keep = lamps;
		for ( size_t i = lamps; i < scene.sources.size(); ++i ) {
			auto glass = scene.sources[i];
			if ( glass.owner != noOwner ) {
				auto& lamp = scene.sources[glass.owner];
				glass.gain = lamp.gain;
				glass.profile = lamp.profile;
				glass.tint = lamp.tint;
				// The luminous mesh already has its filter. Keep
				// its RGB unchanged and use the lamp once.
				if ( !lamp.pane ) {
					lamp = glass;
					continue;
				}
			}
			scene.sources[keep++] = glass;
		}
		scene.sources.resize( keep );
	}
	Scene prepare( const City& city, V3 origin ) const {
		const fixture::Palette palette( city.lights, city.fixtures );
		std::array<Sources::Range, City::capacity> ranges{};
		for ( const auto& p : city.parcels() )
			ranges.at( p.slot ) = { city.lightBegin( p ), city.lightCount( p ) };
		const Sources binding{ palette, city.placement, ranges };
		return prepare( city.parcels(), city.lights, origin, city.hasWindow() ? &city.window() : nullptr,
						&binding );
	}
	Scene prepare( std::span<const City::Parcel> active, std::span<const V4> lights, V3 origin,
				   const City::Clerestory* projector, const Sources* binding = nullptr ) const {
		Scene scene;
		if ( binding &&
			 ( binding->optical.count() != lights.size() || binding->placement.size() != lights.size() ) )
			throw std::invalid_argument( "Mismatched static fixture data" );
		std::vector<unsigned> sourceOf;
		if ( binding )
			sourceOf.assign( lights.size(), noOwner );
		for ( size_t slot = 0; slot < lights.size(); ++slot ) {
			const auto lamp = lights[slot];
			if ( !illuminates( lamp, origin ) )
				continue;
			Emitter source{ ( lamp.xyz - origin ) / PitchCm + centre, lamp.w };
			if ( binding ) {
				const auto mode = binding->placement[slot].transfer;
				if ( mode == fixture::Transfer::Dynamic )
					continue;
				if ( mode != fixture::Transfer::Static )
					throw std::invalid_argument( "Unknown fixture transfer" );
				sourceOf[slot] = unsigned( scene.sources.size() );
				source.profile = binding->optical.uuid( unsigned( slot ) );
				source.tint = binding->optical.at( unsigned( slot ) ).xyz;
				source.angular = transfer::Angular::forLamp( binding->placement[slot] );
			}
			scene.sources.push_back( source );
		}
		const size_t gasCount = scene.sources.size();
		collect( active, origin, scene, [&]( const Packet& packet, V3 base ) {
			if ( packet.geometryOnly )
				throw std::logic_error( "Missing static emitter capture" );
			if ( packet.lastLight ) {
				if ( !binding )
					throw std::invalid_argument( "Missing luminous glass source data" );
				(void)binding->ordinal( packet.parcel.slot, packet.lastLight );
			}
			for ( const auto& pane : packet.panes ) {
				if ( pane.area < .0625f || simd_any( base + pane.high / PitchCm < 0.f ) ||
					 simd_any( base + pane.low / PitchCm >= centre * 2.f ) )
					continue;
				if ( pane.light ) {
					const unsigned owner = sourceOf[binding->ordinal( packet.parcel.slot, pane.light )];
					// An off, dynamic or out-of-field owner never turns its
					// emitting geometry into an independent static light.
					if ( owner == noOwner )
						continue;
					auto& lamp = scene.sources[owner];
					Emitter glass{ base, 0.f, &pane, false, owner };
					glass.angular = lamp.angular;
					glass.hemispheres = glass.angular.facing( pane.axis );
					for ( const auto& patch : pane.patches )
						lamp.linkedPower +=
							fixture::luminance( patch.flux.xyz ) * glass.hemispheres[patch.a.w < 0.f];
					scene.sources.push_back( glass );
				} else if ( !projector || !pane.covers( projector->source() - packet.parcel.origin ) ) {
					scene.sources.push_back( { base, 1.f, &pane, true } );
				}
			}
		} );
		if ( binding ) {
			distribute( scene, gasCount );
			return scene;
		}
		// Geometry-only fixtures without a City registry can still exercise
		// the bounded proxy test. Live and offline City data use explicit tags.
		// Associate only after every packet has contributed its
		// visibility. A wall may be stored in the following parcel.
		size_t keep = gasCount;
		for ( size_t i = gasCount; i < scene.sources.size(); ++i ) {
			const auto glass = scene.sources[i];
			const auto& pane = *glass.pane;
			size_t proxy = 0;
			for ( ; proxy < gasCount; ++proxy ) {
				const auto& lamp = scene.sources[proxy];
				if ( lamp.pane || !pane.covers( ( lamp.position - glass.position ) * PitchCm ) )
					continue;
				const V3 low = glass.position + pane.low / PitchCm, high = glass.position + pane.high / PitchCm;
				auto hides = [&]( const auto& panel ) { return panel.obscures( lamp.position, low, high ); };
				if ( std::none_of( scene.panels.begin(), scene.panels.end(), hides ) )
					break;
			}
			if ( proxy == gasCount ) {
				scene.sources[keep++] = glass;
				continue;
			}
			// The lamp still owns its direct path. Only redirect the
			// original indirect budget through the coloured glass.
			auto& lamp = scene.sources[proxy];
			// Mesh construction has applied the fixture tint once. Keep
			// the resulting spectral shape and match only total power.
			const float flux = simd_dot( lamp.tint, luminance ) * unitFlux * lamp.gain;
			lamp.position = glass.position;
			lamp.gain = flux / simd_dot( pane.total, luminance );
			lamp.pane = glass.pane;
		}
		scene.sources.resize( keep );
		return scene;
	}
	// Estimate only relative scheduling work. Partition boundaries never
	// enter the estimator. Each task receives a contiguous source range.
	static size_t trials( const Emitter& source ) {
		if ( !source.pane )
			return liveSamples;
		auto& pane = *source.pane;
		const auto paths =
			pane.patches.size() + size_t( source.direct ? 6.f * pane.area : float( liveSamples ) );
		// Independent panes record both the primary and reflected path.
		return source.direct ? paths * 2 : paths;
	}
	template <int samples>
	static void traceSources( const Scene& scene, V4* mass, std::vector<float>& volumes,
							  transfer::Visibility* view ) {
		const auto& sources = scene.sources;
		transfer::Immediate direct{ mass };
		if ( samples != liveSamples || sources.size() < 4 ) {
			for ( const auto& source : sources )
				scatter<samples>( scene, direct, source );
			volumes = scene.volumes();
			return;
		}
		constexpr size_t bound = 36;
		const size_t lanes = std::min( bound, sources.size() );
		auto logs = std::make_unique_for_overwrite<transfer::Traces[]>( lanes );
		std::array<size_t, bound + 1> range{};
		size_t sum = 0, prefix = 0, taken = 0;
		for ( const auto& e : sources )
			sum += trials( e );
		for ( size_t job = 1; job < lanes; job++ ) {
			while ( taken < sources.size() && prefix < sum * job / lanes )
				prefix += trials( sources[taken++] );
			range[job] = taken;
		}
		range[lanes] = sources.size();
		auto trace = [&]( size_t j, auto sink ) {
			for ( size_t i = range[j]; i < range[j + 1]; i++ )
				scatter<samples>( scene, sink, sources[i] );
		};
		// Run all trace lanes + volumes() across all 18 Apple Silicon cores;
		// Visibility::prepare() itself runs on 18 cores so run it cleanly outside to avoid 1-core straggling!
		engine::core::allCoreTeam().parallelForDeterministic( lanes + 1, [&]( size_t j ) {
			if ( j == 0 )
				volumes = scene.volumes();
			else {
				const auto index = j - 1;
				trace( index, transfer::Traces::Writer{ &logs[index] } );
			}
		} );
		if ( view )
			view->prepare();
		// A dense lane can exhaust its fixed byte budget. Discard that
		// lane only and retrace it directly in the same source order.
		for ( size_t j = 0; j < lanes; j++ ) {
			if ( logs[j].full )
				trace( j, direct );
			else
				logs[j].commit( direct );
		}
	}
	template <int samples> static Volume solve( const Scene& scene, transfer::Visibility* view = nullptr ) {
		if ( scene.sources.empty() )
			return Volume( count );
		std::vector<V4> flux( count );
		std::vector<float> volumes;
		traceSources<samples>( scene, flux.data(), volumes, view );
		engine::core::allCoreTeam().parallelForRangesDynamic(
			count, 2048, [&]( size_t begin, size_t end, uint32_t ) noexcept {
				for ( size_t k = begin; k < end; ++k )
					if ( volumes[k] != 1.f )
						flux[k] /= volumes[k];
			} );
		Volume field( count );
		engine::core::allCoreTeam().parallelForDeterministic( Height - 2, [&]( size_t layer ) {
			const int z = 1 + int( layer );
			for ( int y = 1; y < Width - 1; ++y )
				for ( int x = 1; x < Width - 1; ++x ) {
					const int i = index( x, y, z );
					const V4 value = Scene::redistribute( scene.cells.data(), flux.data(), volumes.data(), i );
					if ( !simd_all( simd_abs( value ) <= 65504.f ) )
						throw std::overflow_error( "Static light exceeds half-float range" );
					field[i] = __builtin_convertvector( value, Texel );
				}
		} );
		return field;
	}

	// Project each structural triangle onto its dominant plane and sample
	// at cell centres. Sub-cell trim and glass must not seal up the lamp.
	static void rasterize( Packet& packet, const Vertex& a, const Vertex& b, const Vertex& c ) {
		if ( a.p.w == 45 ) {
			if ( packet.geometryOnly )
				return;
			const auto light = Pane::ordinal( a, b, c );
			packet.lastLight = std::max( packet.lastLight, light );
			Pane::append( packet.panes, a, b, c, light );
			return;
		}
		if ( a.c.w > 0.f || !City::opaqueForGas( a ) )
			return;
		const V3 ab = b.p.xyz - a.p.xyz, ac = c.p.xyz - a.p.xyz;
		const V3 area = simd_abs( simd_cross( ab, ac ) );
		if ( simd_reduce_max( area ) < .125f * PitchCm * PitchCm )
			return;
		const int axis = area.x >= area.y && area.x >= area.z ? 0 : area.y >= area.z ? 1 : 2;
		constexpr float invPitch = 1.f / PitchCm;
		V3 low = simd_min( a.p.xyz, simd_min( b.p.xyz, c.p.xyz ) ) * invPitch;
		V3 high = simd_max( a.p.xyz, simd_max( b.p.xyz, c.p.xyz ) ) * invPitch;
		if ( high.z < -Height / 2 || low.z > Height / 2 )
			return;
		const V3 colour = ( a.c.xyz + b.c.xyz + c.c.xyz ) * ( a.p.w == 44 ? .18f / 3.f : 1.f / 3.f );
		if ( !simd_all( low > -127.f ) || !simd_all( high < 127.f ) ||
			 !std::isfinite( simd_reduce_add( colour ) + area[axis] ) )
			throw std::invalid_argument( "Invalid static lighting triangle" );
		// District and parcel anchors have z=0. No legal view can read
		// face rows outside the height of this world-space field.
		low.z = std::max( low.z, -float( Height / 2 ) );
		high.z = std::min( high.z, float( Height / 2 ) );
		// Black is an absorber. A nonzero top byte distinguishes it from
		// empty space. Prefer the larger patch at coincident crossings.
		const uint32_t paint = transfer::colour( colour, area[axis] );
		const int i = ( axis + 1 ) % 3, j = ( axis + 2 ) % 3;
		const float abi = ab[i], abj = ab[j], aci = ac[i], acj = ac[j];
		const float inv = 1.f / ( abi * acj - abj * aci );
		const float apI = a.p[i], apJ = a.p[j], apA = a.p[axis];
		const float abA = ab[axis], acA = ac[axis];
		const int y0 = int( ceilf( low[j] - .5f ) ), y1 = int( floorf( high[j] - .5f ) );
		const int x0 = int( ceilf( low[i] - .5f ) ), x1 = int( floorf( high[i] - .5f ) );
		for ( int y = y0; y <= y1; ++y ) {
			const float dy = ( y + .5f ) * PitchCm - apJ;
			for ( int x = x0; x <= x1; ++x ) {
				const float dx = ( x + .5f ) * PitchCm - apI;
				const float u = ( dx * acj - dy * aci ) * inv;
				const float v = ( dy * abi - dx * abj ) * inv;
				if ( u < -.00001f || v < -.00001f || u + v > 1.00001f )
					continue;
				int8_t at[3];
				at[i] = int8_t( x );
				at[j] = int8_t( y );
				at[axis] = int8_t( floorf( .5f + ( apA + abA * u + acA * v ) * invPitch ) );
				packet.faces.push_back( { at[0], at[1], at[2], uint8_t( axis ), paint } );
			}
		}
	}

	struct Path {
		V3 beam;		// Uniform solid angle around the fixture
		V3 diffuse;		// Independent cosine-weighted hemisphere
		V3 outgoing;	// Cosine-weighted direction from an area source
		V2 barycentric; // Uniform position on a luminous triangle
	};
	template <int samples> static std::array<Path, samples> quadrature() {
		std::array<Path, samples> paths;
		auto radical = []( int index, int base ) {
			float sum = 0.f, place = 1.f;
			for ( ; index; index /= base ) {
				place /= base;
				sum += ( index % base ) * place;
			}
			return sum;
		};
		constexpr float tau = 2.f * std::numbers::pi_v<float>;
		for ( int i = 0; i < samples; ++i ) {
			const float z = ( 2 * i + 1.f ) / samples - 1.f, r = sqrtf( 1.f - z * z );
			const float phi = tau * radical( i + 1, 2 );
			const float v = radical( i + 1, 3 ), theta = tau * radical( i + 1, 5 );
			const float area = radical( i + 1, 7 );
			V2 uv{ radical( i + 1, 11 ), radical( i + 1, 13 ) };
			if ( uv.x + uv.y > 1.f )
				uv = 1.f - uv;
			paths[i] = { { r * cosf( phi ), r * sinf( phi ), z },
						 { sqrtf( v ) * cosf( theta ), sqrtf( v ) * sinf( theta ), sqrtf( 1.f - v ) },
						 { sqrtf( area ) * cosf( phi ), sqrtf( area ) * sinf( phi ), sqrtf( 1.f - area ) },
						 uv };
		}
		return paths;
	}

	// Traverse faces in distance order. Registered fixtures only collect
	// a reflected path. Independent panes also contribute their direct light.

	static V4 radiance( V3 rgb, V3 direction ) {
		return simd_make_float4( rgb, -direction.z * simd_dot( rgb, luminance ) );
	}
	template <bool direct, class Output>
	static void cast( const Scene& scene, Output flux, V3 source, V3 beam, V3 diffuse, V3 energy ) {
		// For a registered emitter only the first reflector can contribute.
		// Once the vertical profile is exactly zero, every farther hit is dark.
		// Leave a 1 cm guard against floating-point inversion of the cutoff.
		float reach = float( LightReachCm ) / PitchCm;
		if constexpr ( !direct ) {
			const float vertical = std::abs( beam.z ) * PitchCm;
			if ( vertical * reach > GasHeightEndCm + 1.f )
				reach = ( GasHeightEndCm + 1.f ) / vertical;
		}
		const auto hit = scene.trace<direct>( flux, source, beam, reach, radiance( energy, beam ) );
		if ( !( hit.paint & 0x00ffffff ) )
			return;
		float weight = 1.f;
		if constexpr ( !direct ) {
			const float cm = hit.distance * PitchCm, d2 = cm * cm;
			weight = d2 / ( d2 + GasSoftCm2 ) * gasProfile( d2, fabsf( beam.z ) * cm );
		}
		const V3 reflectance{ float( hit.paint & 255 ), float( ( hit.paint >> 8 ) & 255 ),
							  float( ( hit.paint >> 16 ) & 255 ) };
		const V3 rgb = reflectance * energy * ( weight / 255.f );
		const int axis = hit.axis;
		V3 reflected;
		reflected[axis] = -copysignf( diffuse.z, beam[axis] );
		reflected[( axis + 1 ) % 3] = diffuse.x;
		reflected[( axis + 2 ) % 3] = diffuse.y;

		// Move a short distance along the true normal, not to a
		// rounded voxel face. The reflected lobe uses that same normal.
		V3 p = source + beam * hit.distance;
		if ( hit.panel && ( !hit.panel->aligned() || hit.panel->d != std::round( hit.panel->d ) ) ) {
			const auto n = hit.panel->normal();
			V3 tangent{};
			tangent[( axis + 1 ) % 3] = 1.f;
			if ( !hit.panel->aligned() )
				tangent = simd_normalize( tangent - n * simd_dot( n, tangent ) );
			const float side = -copysignf( 1.f, simd_dot( n, beam ) );
			reflected = n * ( side * diffuse.z ) + tangent * diffuse.x + simd_cross( n, tangent ) * diffuse.y;
			p += n * ( side * .0001f );
		} else
			p[axis] = roundf( p[axis] ) - copysignf( .0001f, beam[axis] );
		if ( inside( p ) )
			scene.trace<true>( flux, p, reflected, secondaryReach, radiance( rgb, reflected ) );
	}

	template <int samples> static const auto& directions() {
		static const auto paths = quadrature<samples>();
		return paths;
	}
	template <int samples, class Output>
	static void scatter( const Scene& scene, Output flux, const Emitter& emitter ) {
		const auto& paths = directions<samples>();
		const bool directed = emitter.angular.beam.fraction > 0.f;
		std::array<float, samples> weights;
		if ( !emitter.pane ) {
			// A unit lamp has intensity pi*230000. Photon flux 4*pi*I/N
			// times length / (4*pi*volume) gives mean incoming radiance.
			float total = samples;
			if ( directed )
				total = emitter.angular.weights( weights.data(), samples, [&]( int i ) {
					return simd_dot( emitter.angular.axis, paths[i].beam );
				} );
			if ( !( total > 0.f ) )
				return;
			const auto energy = emitter.tint * ( emitter.gain * unitFlux / total );
			for ( int i = 0; i < samples; ++i ) {
				const auto& path = paths[i];
				cast<false>( scene, flux, emitter.position, path.beam, path.diffuse,
							 directed ? energy * weights[i] : energy );
			}
			return;
		}
		const auto& pane = *emitter.pane;
		const int axis = pane.axis;
		const float density = emitter.direct ? 6.f : float( liveSamples ) / pane.area;
		static_assert( samples % liveSamples == 0 );
		for ( const auto& piece : pane.patches ) {
			const int trials =
				std::clamp( int( ceilf( piece.u.w * density ) ), 1, liveSamples ) * ( samples / liveSamples );
			int k = int( piece.v.w ) % samples;
			float scale = emitter.gain / trials;
			if ( directed ) {
				const auto& angle = emitter.angular;
				const V3 local{ angle.axis[( axis + 1 ) % 3], angle.axis[( axis + 2 ) % 3],
								angle.axis[axis] * piece.a.w };
				int path = k;
				const float sum = angle.weights( weights.data(), trials, [&]( int ) {
					float projected = simd_dot( local, paths[path].outgoing );
					if ( ++path == samples )
						path = 0;
					return projected;
				} );
				const float area = emitter.hemispheres[piece.a.w < 0.f];
				if ( !( sum > 0.f && area > 0.f ) )
					continue;
				scale = emitter.gain * area / sum;
			}
			const V3 energy = piece.flux.xyz * scale;
			for ( int i = 0; i < trials; ++i ) {
				const auto& path = paths[k];
				if ( ++k == samples )
					k = 0;
				V3 p = emitter.position +
					   ( piece.a.xyz + piece.u.xyz * path.barycentric.x + piece.v.xyz * path.barycentric.y ) /
						   PitchCm;
				p = scene.emitter( p, axis, piece.a.w );
				if ( !inside( p ) )
					continue;
				V3 direction;
				direction[axis] = piece.a.w * path.outgoing.z;
				direction[( axis + 1 ) % 3] = path.outgoing.x;
				direction[( axis + 2 ) % 3] = path.outgoing.y;
				if ( emitter.direct )
					cast<true>( scene, flux, p, direction, path.diffuse, energy );
				else
					cast<false>( scene, flux, p, direction, path.diffuse,
								 directed ? energy * weights[i] : energy );
			}
		}
	}
};
} // namespace orra::bake
