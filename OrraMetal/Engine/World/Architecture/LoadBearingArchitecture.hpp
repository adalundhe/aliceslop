#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/World/Architecture/LoadBearingArchitecture.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::world::architecture {

namespace detail {

[[nodiscard]] inline float finiteOr( float v, float fallback ) noexcept {
	return std::isfinite( v ) ? v : fallback;
}

[[nodiscard]] inline bool isFinite3( const float v[3] ) noexcept {
	return std::isfinite( v[0] ) && std::isfinite( v[1] ) && std::isfinite( v[2] );
}

[[nodiscard]] inline float clampF( float v, float lo, float hi ) noexcept {
	if ( !std::isfinite( v ) ) {
		return lo;
	}
	return v < lo ? lo : ( v > hi ? hi : v );
}

[[nodiscard]] inline float dist3( const float a[3], const float b[3] ) noexcept {
	const float dx = b[0] - a[0];
	const float dy = b[1] - a[1];
	const float dz = b[2] - a[2];
	return std::sqrt( dx * dx + dy * dy + dz * dz );
}

[[nodiscard]] inline ArchitectureMaterialProps defaultMaterialProps( ArchitectureMaterialKind kind ) noexcept {
	constexpr std::array<ArchitectureMaterialProps, kArchMaterialCount> kDefaults = { {
		// StoneMasonry: strong in compression (25 MPa), weak in tension (0.45 MPa).
		{ 2400.0f, 22.0f, 25.0f, 0.45f, 0.90f, 0.60f, 0.65f, 180.0f },
		// Timber: structural oak/fir, balanced bending & axial tension parallel to grain.
		{ 650.0f, 12.0f, 34.0f, 28.0f, 6.5f, 42.0f, 0.25f, 1400.0f },
		// ReinforcedConcrete: composite concrete + rebar tension resistance.
		{ 2450.0f, 32.0f, 32.0f, 8.5f, 4.8f, 14.0f, 0.55f, 950.0f },
		// StructuralSteel: high symmetric tensile & compressive strength (355 MPa).
		{ 7850.0f, 200.0f, 355.0f, 355.0f, 205.0f, 355.0f, 0.05f, 4500.0f },
		// PlasterPartition: lightweight non-structural room divider.
		{ 1200.0f, 4.0f, 3.0f, 0.50f, 0.40f, 0.60f, 0.30f, 45.0f },
	} };
	const size_t idx = static_cast<size_t>( kind );
	return idx < kDefaults.size() ? kDefaults[idx] : kDefaults[0];
}

inline void readMaterialProps( engine::core::ConfigReader& mr, ArchitectureMaterialProps& out ) {
	out.densityKgM3 = mr.requireFloat( "density_kg_m3", 50.0f, 20000.0f );
	out.youngsModulusGPa = mr.requireFloat( "youngs_modulus_gpa", 0.1f, 1000.0f );
	out.compressiveStrengthMPa = mr.requireFloat( "compressive_strength_mpa", 0.1f, 2000.0f );
	out.tensileStrengthMPa = mr.requireFloat( "tensile_strength_mpa", 0.05f, 2000.0f );
	out.shearStrengthMPa = mr.requireFloat( "shear_strength_mpa", 0.05f, 1500.0f );
	out.flexuralStrengthMPa = mr.requireFloat( "flexural_strength_mpa", 0.05f, 2000.0f );
	out.mohrCoulombFriction = mr.requireFloat( "mohr_coulomb_friction", 0.0f, 2.0f );
	out.fractureEnergyJm2 = mr.requireFloat( "fracture_energy_jm2", 1.0f, 100000.0f );
}

[[nodiscard]] inline bool materialPropsValid( const ArchitectureMaterialProps& m ) noexcept {
	return std::isfinite( m.densityKgM3 ) && m.densityKgM3 > 0.0f && std::isfinite( m.youngsModulusGPa ) &&
		   m.youngsModulusGPa > 0.0f && std::isfinite( m.compressiveStrengthMPa ) &&
		   m.compressiveStrengthMPa > 0.0f && std::isfinite( m.tensileStrengthMPa ) &&
		   m.tensileStrengthMPa > 0.0f && std::isfinite( m.shearStrengthMPa ) && m.shearStrengthMPa > 0.0f &&
		   std::isfinite( m.flexuralStrengthMPa ) && m.flexuralStrengthMPa > 0.0f &&
		   std::isfinite( m.mohrCoulombFriction ) && m.mohrCoulombFriction >= 0.0f &&
		   std::isfinite( m.fractureEnergyJm2 ) && m.fractureEnergyJm2 > 0.0f;
}

} // namespace detail

struct ArchitectureCapacityConfig {
	uint32_t maxNodes = 512u;
	uint32_t maxMembers = 1024u;
	uint32_t maxRooms = 128u;
	uint32_t maxPortals = 256u;
	uint32_t maxShapes = 1024u;
	uint32_t maxStreetNodes = 256u;
	uint32_t maxStreetSegments = 512u;
	uint32_t maxCityLots = 128u;
	uint32_t maxCollapseEvents = 256u;

	[[nodiscard]] bool operator==( const ArchitectureCapacityConfig& ) const noexcept = default;
};

struct ArchitectureGrammarConfig {
	float defaultStoryHeightM = 3.2f;
	float defaultBaySpanM = 4.0f;
	float minDoorWidthM = 0.9f;
	float minDoorHeightM = 2.1f;
	float minCorridorWidthM = 1.4f;
	float stairRiserHeightM = 0.18f;
	float stairTreadDepthM = 0.28f;
	float roofPitchDeg = 32.0f;
	float floorLiveLoadKPa = 2.0f;
	float roofLiveLoadKPa = 1.0f;
	float sewerDepthM = 3.5f;

	[[nodiscard]] bool operator==( const ArchitectureGrammarConfig& ) const noexcept = default;
};

// Strict mirrored configuration schema for
// OrraMetal/Engine/Config/World/Architecture/load_bearing_architecture_config.json.
struct LoadBearingArchitectureConfig {
	bool enabled = true;
	bool strictZeroAllocSteadyState = true;
	float gravityMps2 = kArchStandardGravityMps2;
	float safetyFactorLimit = 1.0f;
	uint32_t maxRedistributionIterations = 16u;
	uint32_t maxCascadeDepth = 8u;
	float archThrustTransferRatio = 0.85f;
	float minKtWeakeningFactor = 1.0f;
	float maxKtWeakeningFactor = 12.0f;
	float collapseEnergyToDebrisRatio = 0.35f;
	ArchitectureCapacityConfig capacity{};
	ArchitectureGrammarConfig grammar{};
	std::array<ArchitectureMaterialProps, kArchMaterialCount> materials{ {
		detail::defaultMaterialProps( ArchMatStoneMasonry ),
		detail::defaultMaterialProps( ArchMatTimber ),
		detail::defaultMaterialProps( ArchMatReinforcedConcrete ),
		detail::defaultMaterialProps( ArchMatStructuralSteel ),
		detail::defaultMaterialProps( ArchMatPlasterPartition ),
	} };

	[[nodiscard]] bool isValid() const noexcept {
		if ( !std::isfinite( gravityMps2 ) || gravityMps2 < 0.0f || gravityMps2 > 50.0f ) {
			return false;
		}
		if ( !std::isfinite( safetyFactorLimit ) || safetyFactorLimit < 0.25f || safetyFactorLimit > 5.0f ) {
			return false;
		}
		if ( maxRedistributionIterations < 1u || maxRedistributionIterations > 64u || maxCascadeDepth < 1u ||
			 maxCascadeDepth > 32u ) {
			return false;
		}
		if ( !std::isfinite( archThrustTransferRatio ) || archThrustTransferRatio < 0.10f ||
			 archThrustTransferRatio > 0.98f ) {
			return false;
		}
		if ( !std::isfinite( minKtWeakeningFactor ) || !std::isfinite( maxKtWeakeningFactor ) ||
			 minKtWeakeningFactor < 1.0f || minKtWeakeningFactor > maxKtWeakeningFactor ) {
			return false;
		}
		if ( !std::isfinite( collapseEnergyToDebrisRatio ) || collapseEnergyToDebrisRatio <= 0.0f ||
			 collapseEnergyToDebrisRatio > 1.0f ) {
			return false;
		}
		if ( capacity.maxNodes < 8u || capacity.maxMembers < 8u || capacity.maxRooms < 1u ||
			 capacity.maxPortals < 1u || capacity.maxShapes < 8u || capacity.maxStreetNodes < 4u ||
			 capacity.maxStreetSegments < 4u || capacity.maxCityLots < 1u || capacity.maxCollapseEvents < 4u ) {
			return false;
		}
		if ( !std::isfinite( grammar.defaultStoryHeightM ) || grammar.defaultStoryHeightM < 2.2f ||
			 !std::isfinite( grammar.defaultBaySpanM ) || grammar.defaultBaySpanM < 2.0f ||
			 !std::isfinite( grammar.minDoorWidthM ) || grammar.minDoorWidthM < 0.6f ||
			 !std::isfinite( grammar.minDoorHeightM ) || grammar.minDoorHeightM < 1.8f ||
			 !std::isfinite( grammar.roofPitchDeg ) || grammar.roofPitchDeg < 5.0f ||
			 grammar.roofPitchDeg > 65.0f ) {
			return false;
		}
		for ( const auto& mat : materials ) {
			if ( !detail::materialPropsValid( mat ) ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] const ArchitectureMaterialProps& material( ArchitectureMaterialKind kind ) const noexcept {
		const size_t idx = static_cast<size_t>( kind );
		return idx < materials.size() ? materials[idx] : materials[0];
	}

	[[nodiscard]] static engine::core::ConfigResult<LoadBearingArchitectureConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		LoadBearingArchitectureConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		cfg.enabled = r.requireBool( "enabled" );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );
		cfg.gravityMps2 = r.requireFloat( "gravity_mps2", 0.0f, 50.0f );
		cfg.safetyFactorLimit = r.requireFloat( "safety_factor_limit", 0.25f, 5.0f );
		cfg.maxRedistributionIterations = r.requireUint( "max_redistribution_iterations", 1u, 64u );
		cfg.maxCascadeDepth = r.requireUint( "max_cascade_depth", 1u, 32u );
		cfg.archThrustTransferRatio = r.requireFloat( "arch_thrust_transfer_ratio", 0.10f, 0.98f );
		cfg.minKtWeakeningFactor = r.requireFloat( "min_kt_weakening_factor", 1.0f, 10.0f );
		cfg.maxKtWeakeningFactor = r.requireFloat( "max_kt_weakening_factor", 1.0f, 50.0f );
		cfg.collapseEnergyToDebrisRatio = r.requireFloat( "collapse_energy_to_debris_ratio", 0.01f, 1.0f );

		r.requireObject( "capacity", [&]( engine::core::ConfigReader& c ) {
			cfg.capacity.maxNodes = c.requireUint( "max_nodes", 8u, 16384u );
			cfg.capacity.maxMembers = c.requireUint( "max_members", 8u, 32768u );
			cfg.capacity.maxRooms = c.requireUint( "max_rooms", 1u, 4096u );
			cfg.capacity.maxPortals = c.requireUint( "max_portals", 1u, 8192u );
			cfg.capacity.maxShapes = c.requireUint( "max_shapes", 8u, 32768u );
			cfg.capacity.maxStreetNodes = c.requireUint( "max_street_nodes", 4u, 8192u );
			cfg.capacity.maxStreetSegments = c.requireUint( "max_street_segments", 4u, 16384u );
			cfg.capacity.maxCityLots = c.requireUint( "max_city_lots", 1u, 4096u );
			cfg.capacity.maxCollapseEvents = c.requireUint( "max_collapse_events", 4u, 8192u );
		} );

		r.requireObject( "grammar", [&]( engine::core::ConfigReader& g ) {
			cfg.grammar.defaultStoryHeightM = g.requireFloat( "default_story_height_m", 2.2f, 8.0f );
			cfg.grammar.defaultBaySpanM = g.requireFloat( "default_bay_span_m", 2.0f, 12.0f );
			cfg.grammar.minDoorWidthM = g.requireFloat( "min_door_width_m", 0.6f, 3.0f );
			cfg.grammar.minDoorHeightM = g.requireFloat( "min_door_height_m", 1.8f, 4.5f );
			cfg.grammar.minCorridorWidthM = g.requireFloat( "min_corridor_width_m", 0.9f, 6.0f );
			cfg.grammar.stairRiserHeightM = g.requireFloat( "stair_riser_height_m", 0.12f, 0.24f );
			cfg.grammar.stairTreadDepthM = g.requireFloat( "stair_tread_depth_m", 0.22f, 0.45f );
			cfg.grammar.roofPitchDeg = g.requireFloat( "roof_pitch_deg", 5.0f, 65.0f );
			cfg.grammar.floorLiveLoadKPa = g.requireFloat( "floor_live_load_kpa", 0.0f, 25.0f );
			cfg.grammar.roofLiveLoadKPa = g.requireFloat( "roof_live_load_kpa", 0.0f, 15.0f );
			cfg.grammar.sewerDepthM = g.requireFloat( "sewer_depth_m", 1.5f, 20.0f );
		} );

		r.requireObject( "materials", [&]( engine::core::ConfigReader& ms ) {
			ms.requireObject( "stone_masonry", [&]( engine::core::ConfigReader& m ) {
				detail::readMaterialProps( m, cfg.materials[ArchMatStoneMasonry] );
			} );
			ms.requireObject( "timber", [&]( engine::core::ConfigReader& m ) {
				detail::readMaterialProps( m, cfg.materials[ArchMatTimber] );
			} );
			ms.requireObject( "reinforced_concrete", [&]( engine::core::ConfigReader& m ) {
				detail::readMaterialProps( m, cfg.materials[ArchMatReinforcedConcrete] );
			} );
			ms.requireObject( "structural_steel", [&]( engine::core::ConfigReader& m ) {
				detail::readMaterialProps( m, cfg.materials[ArchMatStructuralSteel] );
			} );
			ms.requireObject( "plaster_partition", [&]( engine::core::ConfigReader& m ) {
				detail::readMaterialProps( m, cfg.materials[ArchMatPlasterPartition] );
			} );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<LoadBearingArchitectureConfig>( std::move( st ).error() );
		}
		if ( cfg.minKtWeakeningFactor > cfg.maxKtWeakeningFactor ) {
			return engine::core::configErr<LoadBearingArchitectureConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				std::string( filePath ),
				"min_kt_weakening_factor",
				0u,
				0u,
				"min_kt_weakening_factor must be <= max_kt_weakening_factor",
			} );
		}
		return engine::core::configOk<LoadBearingArchitectureConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const LoadBearingArchitectureConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<LoadBearingArchitectureConfig>(
			"World/Architecture/LoadBearingArchitecture" );
	}
};

struct BuildingSpec {
	uint64_t seed = 1337ull;
	uint32_t structureId = 1u;
	float originM[3]{ 0.0f, 0.0f, 0.0f };
	uint32_t baysX = 2u;
	uint32_t baysY = 2u;
	uint32_t stories = 3u;
	float baySpanX_m = 4.0f;
	float baySpanY_m = 4.0f;
	float storyHeightM = 3.2f;
	ArchitectureMaterialKind primaryMaterial = ArchMatStoneMasonry;
	ArchitectureMaterialKind floorBeamMaterial = ArchMatTimber;
	RoofKind roofKind = RoofPitchedGable;
	bool includeInteriorFloorplan = true;
	bool includeNonLoadBearingPartitions = true;
	bool includeOpenings = true;
};

struct BridgeSpec {
	uint64_t seed = 4242ull;
	uint32_t structureId = 2u;
	float originM[3]{ 0.0f, 0.0f, 0.0f };
	BridgeKind kind = BridgeMasonryArch;
	float spanLengthM = 12.0f;
	float deckWidthM = 4.0f;
	float riseOrTowerHeightM = 3.5f;
	float deckElevationM = 4.2f;
	uint32_t segmentCount = 7u;
	uint32_t spanCount = 1u;
	ArchitectureMaterialKind primaryMaterial = ArchMatStoneMasonry;
	ArchitectureMaterialKind cableOrChordMaterial = ArchMatStructuralSteel;
	float liveTrafficLoadKPa = 2.5f;
};

struct DistrictNetworkSpec {
	uint64_t seed = 9001ull;
	float originM[2]{ 0.0f, 0.0f };
	uint32_t blocksX = 3u;
	uint32_t blocksY = 3u;
	float blockSizeX_m = 28.0f;
	float blockSizeY_m = 24.0f;
	float avenueWidthM = 8.0f;
	float sideStreetWidthM = 5.0f;
	float alleyWidthM = 2.4f;
	bool generateSewers = true;
};

struct InteriorConnectivityReport {
	uint32_t totalRooms = 0u;
	uint32_t reachableRooms = 0u;
	uint32_t exteriorEntryRoomId = kArchInvalidId;
	uint32_t totalPortals = 0u;
	uint32_t traversablePortals = 0u;
	uint32_t maxBfsHops = 0u;
	bool allRoomsReachable = false;
};

struct StreetNetworkConnectivityReport {
	uint32_t surfaceNodeCount = 0u;
	uint32_t reachableSurfaceNodes = 0u;
	uint32_t sewerNodeCount = 0u;
	uint32_t reachableSewerNodes = 0u;
	uint32_t manholeShaftCount = 0u;
	uint32_t alleyCount = 0u;
	uint32_t lotCount = 0u;
	bool surfaceFullyConnected = false;
	bool sewerConnectedToSurface = false;
};

// Unit-converted (centimeters + SI kinematics) payload ready to feed DestructionSystem::DebrisDetachedEvent.
struct DestructionHandoffRecord {
	uint32_t structureId = 0u;
	uint32_t memberId = 0u;
	uint32_t islandId = 0u;
	float worldPosCm[3]{};
	float halfExtCm[3]{};
	float linearVelMps[3]{};
	float angularVelRadS[3]{};
	float impulseNs[3]{};
	float breachNormal[3]{ 0.0f, 0.0f, 1.0f };
	float massKg = 0.0f;
	float fractureEnergyJ = 0.0f;
	float openingAreaM2 = 0.0f;
	uint8_t destructionMaterialSlot = 0u;
	uint8_t failureMode = FailNone;
	uint8_t cause = CollapseCauseNone;
	uint8_t cascadeWave = 0u;
};
static_assert( std::is_trivially_copyable_v<DestructionHandoffRecord> );

[[nodiscard]] inline DestructionHandoffRecord
makeDestructionHandoff( const StructuralCollapseEvent& ev ) noexcept {
	DestructionHandoffRecord out{};
	out.structureId = ev.structureId;
	out.memberId = ev.memberId;
	out.islandId = ev.islandId;
	for ( int k = 0; k < 3; ++k ) {
		out.worldPosCm[k] = ev.worldPosM[k] * kArchCmPerM;
		out.halfExtCm[k] = ev.halfExtM[k] * kArchCmPerM;
		out.linearVelMps[k] = ev.linearVelMps[k];
		out.angularVelRadS[k] = ev.angularVelRadS[k];
		out.impulseNs[k] = ev.impulseNs[k];
		out.breachNormal[k] = ev.breachNormal[k];
	}
	out.massKg = ev.massKg;
	out.fractureEnergyJ = ev.fractureEnergyJ;
	out.openingAreaM2 = ev.openingAreaM2;
	out.destructionMaterialSlot = ev.destructionMaterialSlot;
	out.failureMode = ev.failureMode;
	out.cause = ev.cause;
	out.cascadeWave = static_cast<uint8_t>( std::min<uint32_t>( ev.cascadeWave, 255u ) );
	return out;
}

// ============================================================================
// Load-Bearing Procedural Architecture & Structural Equilibrium Engine
//
// Pre-allocates all topology and solver scratch storage once at configure() so
// live structural solves, damage mutations, decay Kt weakening, collapse
// cascades, and connectivity queries perform strictly 0 heap allocations.
// ============================================================================
class LoadBearingArchitectureEngine {
public:
	LoadBearingArchitectureEngine() = default;

	explicit LoadBearingArchitectureEngine( const LoadBearingArchitectureConfig& cfg ) {
		(void)configure( cfg );
	}

	[[nodiscard]] ArchitectureError configure( const LoadBearingArchitectureConfig& cfg ) {
		if ( !cfg.isValid() ) {
			return ArchErrInvalidConfig;
		}
		config_ = cfg;
		clearAllState();
		if ( !config_.enabled ) {
			releaseBuffers();
			return ArchErrNone;
		}
		reserveBuffers();
		return ArchErrNone;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return config_.enabled; }
	[[nodiscard]] const LoadBearingArchitectureConfig& config() const noexcept { return config_; }
	[[nodiscard]] uint32_t structureId() const noexcept { return structureId_; }
	[[nodiscard]] const StructuralSolveSummary& lastSummary() const noexcept { return lastSummary_; }

	[[nodiscard]] std::span<const StructuralNode> nodes() const noexcept { return nodes_; }
	[[nodiscard]] std::span<const StructuralMember> members() const noexcept { return members_; }
	[[nodiscard]] std::span<const ArchitecturalRoom> rooms() const noexcept { return rooms_; }
	[[nodiscard]] std::span<const ArchitecturalPortal> portals() const noexcept { return portals_; }
	[[nodiscard]] std::span<const ArchitecturalShapeCell> shapes() const noexcept { return shapes_; }
	[[nodiscard]] std::span<const StructuralCollapseEvent> collapseEvents() const noexcept {
		return collapseEvents_;
	}
	[[nodiscard]] std::span<const StreetNetworkNode> streetNodes() const noexcept { return streetNodes_; }
	[[nodiscard]] std::span<const StreetNetworkSegment> streetSegments() const noexcept {
		return streetSegments_;
	}
	[[nodiscard]] std::span<const CityBlockLot> cityLots() const noexcept { return cityLots_; }

	void clearCollapseEvents() noexcept { collapseEvents_.clear(); }

	// Resets structural graph buffers without freeing pre-allocated capacity.
	void resetStructure( uint32_t structureId ) noexcept {
		structureId_ = structureId;
		nodes_.clear();
		members_.clear();
		rooms_.clear();
		portals_.clear();
		shapes_.clear();
		collapseEvents_.clear();
		lastSummary_ = {};
		nextIslandId_ = 1u;
	}

	// Low-level deterministic node creation (zero allocation within capacity).
	[[nodiscard]] ArchitectureError addNode( const float posM[3], bool grounded, uint16_t storyIndex,
											 float appliedLoadN, uint16_t extraFlags,
											 uint32_t& outNodeId ) noexcept {
		if ( !config_.enabled ) {
			return ArchErrDisabled;
		}
		if ( !detail::isFinite3( posM ) || !std::isfinite( appliedLoadN ) || appliedLoadN < 0.0f ) {
			return ArchErrNonFiniteInput;
		}
		if ( nodes_.size() >= config_.capacity.maxNodes ) {
			return ArchErrCapacityExceeded;
		}
		const uint32_t id = static_cast<uint32_t>( nodes_.size() );
		StructuralNode n{};
		n.posM[0] = posM[0];
		n.posM[1] = posM[1];
		n.posM[2] = posM[2];
		n.nodeId = id;
		n.appliedLoadN = appliedLoadN;
		n.reactionVerticalN = 0.0f;
		n.storyIndex = storyIndex;
		n.flags = static_cast<uint16_t>( kNodeFlagIntact | ( grounded ? kNodeFlagGrounded : 0u ) | extraFlags );
		n.supportRootId = grounded ? id : kArchInvalidId;
		nodes_.push_back( n );
		outNodeId = id;
		return ArchErrNone;
	}

	// Low-level structural member creation with precomputed section properties (zero allocation within
	// capacity).
	[[nodiscard]] ArchitectureError addMember( uint32_t nodeA, uint32_t nodeB, StructuralRole role,
											   ArchitectureMaterialKind matKind, float widthM, float depthM,
											   uint32_t flags, uint32_t groupId, uint16_t storyIndex,
											   float superimposedLoadN, uint32_t& outMemberId,
											   uint32_t spanPanelIndex = 0u,
											   uint32_t spanPanelCount = 0u ) noexcept {
		if ( !config_.enabled ) {
			return ArchErrDisabled;
		}
		if ( nodeA >= nodes_.size() || nodeB >= nodes_.size() || nodeA == nodeB ) {
			return ArchErrNodeNotFound;
		}
		if ( !std::isfinite( widthM ) || !std::isfinite( depthM ) || !std::isfinite( superimposedLoadN ) ||
			 widthM <= 0.0f || depthM <= 0.0f || superimposedLoadN < 0.0f ) {
			return ArchErrInvalidDimensions;
		}
		if ( members_.size() >= config_.capacity.maxMembers ) {
			return ArchErrCapacityExceeded;
		}

		const StructuralNode& a = nodes_[nodeA];
		const StructuralNode& b = nodes_[nodeB];
		const float len = detail::dist3( a.posM, b.posM );
		if ( !std::isfinite( len ) || len < 1.0e-3f ) {
			return ArchErrInvalidDimensions;
		}

		const ArchitectureMaterialProps& mat = config_.material( matKind );
		const float area = widthM * depthM;
		const float secMod = ( widthM * depthM * depthM ) / 6.0f;
		const float inertia = ( widthM * depthM * depthM * depthM ) / 12.0f;
		const float massKg = mat.densityKgM3 * area * len;

		const uint32_t id = static_cast<uint32_t>( members_.size() );
		StructuralMember m{};
		m.memberId = id;
		m.nodeA = nodeA;
		m.nodeB = nodeB;
		m.groupId = groupId;
		for ( int k = 0; k < 3; ++k ) {
			m.startM[k] = a.posM[k];
			m.endM[k] = b.posM[k];
		}
		m.lengthM = len;
		m.widthM = widthM;
		m.depthM = depthM;
		m.areaM2 = area;
		m.sectionModulusM3 = secMod;
		m.momentOfInertiaM4 = inertia;
		m.selfMassKg = massKg;
		m.superimposedLoadN = superimposedLoadN;
		m.decayKtFactor = config_.minKtWeakeningFactor;
		m.integrity01 = 1.0f;
		m.flags = flags | kMemberFlagIntact;
		m.storyIndex = storyIndex;
		m.islandId = 0u;
		m.role = static_cast<uint8_t>( role );
		m.material = static_cast<uint8_t>( matKind );
		m.failureMode = FailNone;
		m.cascadeWave = 0u;
		m.spanPanelIndex = spanPanelIndex;
		m.spanPanelCount = spanPanelCount;
		members_.push_back( m );
		outMemberId = id;
		return ArchErrNone;
	}

	// ========================================================================
	// 1. CGA Split-Grammar Procedural Multi-Story Building + Interior Generator
	// ========================================================================
	[[nodiscard]] ArchitectureError generateBuilding( const BuildingSpec& spec ) noexcept {
		if ( !config_.enabled ) {
			return ArchErrDisabled;
		}
		if ( !detail::isFinite3( spec.originM ) || !std::isfinite( spec.baySpanX_m ) ||
			 !std::isfinite( spec.baySpanY_m ) || !std::isfinite( spec.storyHeightM ) ) {
			return ArchErrNonFiniteInput;
		}
		if ( spec.baysX < 1u || spec.baysX > 8u || spec.baysY < 1u || spec.baysY > 8u || spec.stories < 1u ||
			 spec.stories > 10u || spec.baySpanX_m < 2.0f || spec.baySpanX_m > 10.0f ||
			 spec.baySpanY_m < 2.0f || spec.baySpanY_m > 10.0f || spec.storyHeightM < 2.4f ||
			 spec.storyHeightM > 7.0f ) {
			return ArchErrInvalidDimensions;
		}

		resetStructure( spec.structureId );

		const uint32_t nx = spec.baysX + 1u;
		const uint32_t ny = spec.baysY + 1u;
		const uint32_t totalStories = spec.stories;
		const float totalW = static_cast<float>( spec.baysX ) * spec.baySpanX_m;
		const float totalD = static_cast<float>( spec.baysY ) * spec.baySpanY_m;
		const float totalH = static_cast<float>( totalStories ) * spec.storyHeightM;

		// Root CGA scope shape cell.
		uint32_t rootShapeId = kArchInvalidId;
		{
			const float rootSize[3]{ totalW, totalD, totalH };
			(void)pushShape( kArchInvalidId, kArchInvalidId, kArchInvalidId, spec.originM, rootSize, 0.0f, 0.0f,
							 0u, 0u, ShapeBox, RoleFoundation, spec.primaryMaterial, 0u, 0u, rootShapeId );
		}

		auto gridIdx = [&]( uint32_t s, uint32_t ix, uint32_t iy ) noexcept -> uint32_t {
			return ( s * ny + iy ) * nx + ix;
		};

		// Step 1: SplitZ -> Foundation grid + Story grid nodes.
		for ( uint32_t s = 0u; s <= totalStories; ++s ) {
			const float z = spec.originM[2] + static_cast<float>( s ) * spec.storyHeightM;
			for ( uint32_t iy = 0u; iy < ny; ++iy ) {
				const float y = spec.originM[1] + static_cast<float>( iy ) * spec.baySpanY_m;
				for ( uint32_t ix = 0u; ix < nx; ++ix ) {
					const float x = spec.originM[0] + static_cast<float>( ix ) * spec.baySpanX_m;
					const float pos[3]{ x, y, z };
					uint32_t nid = 0u;
					const ArchitectureError err =
						addNode( pos, s == 0u, static_cast<uint16_t>( s ), 0.0f, kNodeFlagNone, nid );
					if ( err != ArchErrNone ) {
						return err;
					}
				}
			}
		}

		// Step 2: Foundation grade beams at story 0.
		for ( uint32_t iy = 0u; iy < ny; ++iy ) {
			for ( uint32_t ix = 0u; ix < spec.baysX; ++ix ) {
				uint32_t mid = 0u;
				const ArchitectureError err = addMember(
					gridIdx( 0u, ix, iy ), gridIdx( 0u, ix + 1u, iy ), RoleFoundation, spec.primaryMaterial,
					0.55f, 0.45f, kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagGrounded, 1u, 0u,
					0.0f, mid );
				if ( err != ArchErrNone ) {
					return err;
				}
				emitMemberShape( rootShapeId, mid, kArchInvalidId, ShapeBox, 1u, 1u );
			}
		}
		for ( uint32_t iy = 0u; iy < spec.baysY; ++iy ) {
			for ( uint32_t ix = 0u; ix < nx; ++ix ) {
				uint32_t mid = 0u;
				const ArchitectureError err = addMember(
					gridIdx( 0u, ix, iy ), gridIdx( 0u, ix, iy + 1u ), RoleFoundation, spec.primaryMaterial,
					0.55f, 0.45f, kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagGrounded, 1u, 0u,
					0.0f, mid );
				if ( err != ArchErrNone ) {
					return err;
				}
				emitMemberShape( rootShapeId, mid, kArchInvalidId, ShapeBox, 1u, 1u );
			}
		}

		// Step 3: Load-bearing columns / piers per story (tapered bottom-to-top for realistic load paths).
		const float baseColDim = ( spec.primaryMaterial == ArchMatStructuralSteel ) ? 0.24f
								 : ( spec.primaryMaterial == ArchMatTimber )		? 0.28f
																					: 0.44f;
		for ( uint32_t s = 0u; s < totalStories; ++s ) {
			const float taper = 0.03f * static_cast<float>( totalStories - 1u - s );
			const float colDim = baseColDim + taper;
			for ( uint32_t iy = 0u; iy < ny; ++iy ) {
				for ( uint32_t ix = 0u; ix < nx; ++ix ) {
					const bool perimeter = ( ix == 0u || ix == spec.baysX || iy == 0u || iy == spec.baysY );
					const uint32_t colFlags = kMemberFlagIntact | kMemberFlagLoadBearing |
											  kMemberFlagCompressionPreferred |
											  ( perimeter ? kMemberFlagFacadePerimeter : 0u );
					uint32_t mid = 0u;
					const ArchitectureError err = addMember(
						gridIdx( s, ix, iy ), gridIdx( s + 1u, ix, iy ), RoleColumnPier, spec.primaryMaterial,
						colDim, colDim, colFlags, 10u + s, static_cast<uint16_t>( s ), 0.0f, mid );
					if ( err != ArchErrNone ) {
						return err;
					}
					emitMemberShape( rootShapeId, mid, kArchInvalidId, ShapeColumnPrism, 2u, 10u + s );
				}
			}
		}

		// Step 4: Horizontal floor/eaves beams & floor slabs per upper story level.
		float beamW = 0.16f;
		float beamD = 0.24f;
		if ( spec.floorBeamMaterial == ArchMatReinforcedConcrete ) {
			beamW = 0.22f;
			beamD = 0.34f;
		} else if ( spec.floorBeamMaterial == ArchMatStructuralSteel ) {
			beamW = 0.10f;
			beamD = 0.16f;
		} else if ( spec.floorBeamMaterial == ArchMatStoneMasonry ) {
			beamW = 0.40f;
			beamD = 0.55f;
		}

		const float bayAreaM2 = spec.baySpanX_m * spec.baySpanY_m;
		const float floorLiveN = config_.grammar.floorLiveLoadKPa * 1000.0f * bayAreaM2;
		const float roofLiveN = config_.grammar.roofLiveLoadKPa * 1000.0f * bayAreaM2;
		const float facadeDensity = config_.material( spec.primaryMaterial ).densityKgM3;

		for ( uint32_t s = 1u; s <= totalStories; ++s ) {
			const bool isEaves = ( s == totalStories );
			const float baySuperN = isEaves ? roofLiveN : floorLiveN;
			// Masonry spandrel / parapet facade load supported along exterior perimeter beams.
			const float spandrelThicknessM = 0.24f;
			const float spandrelHeightM = isEaves ? 0.55f : 0.85f;

			// X-spanning beams.
			for ( uint32_t iy = 0u; iy < ny; ++iy ) {
				const bool perimeterY = ( iy == 0u || iy == spec.baysY );
				const float spandrelLoadN = perimeterY
												? ( spandrelThicknessM * spandrelHeightM * spec.baySpanX_m *
													facadeDensity * config_.gravityMps2 )
												: 0.0f;
				const float tribFactor = perimeterY ? 0.25f : 0.50f;
				const float beamSuperN = baySuperN * tribFactor + spandrelLoadN;
				for ( uint32_t ix = 0u; ix < spec.baysX; ++ix ) {
					uint32_t mid = 0u;
					const uint32_t bFlags = kMemberFlagIntact | kMemberFlagLoadBearing |
											( perimeterY ? kMemberFlagFacadePerimeter : 0u );
					const ArchitectureError err = addMember(
						gridIdx( s, ix, iy ), gridIdx( s, ix + 1u, iy ), RoleBeamLintel, spec.floorBeamMaterial,
						beamW, beamD, bFlags, 20u + s, static_cast<uint16_t>( s ), beamSuperN, mid );
					if ( err != ArchErrNone ) {
						return err;
					}
					emitMemberShape( rootShapeId, mid, kArchInvalidId, ShapeBeamPrism, 2u, 20u + s );
				}
			}

			// Y-spanning beams.
			for ( uint32_t iy = 0u; iy < spec.baysY; ++iy ) {
				for ( uint32_t ix = 0u; ix < nx; ++ix ) {
					const bool perimeterX = ( ix == 0u || ix == spec.baysX );
					const float spandrelLoadN = perimeterX
													? ( spandrelThicknessM * spandrelHeightM * spec.baySpanY_m *
														facadeDensity * config_.gravityMps2 )
													: 0.0f;
					const float tribFactor = perimeterX ? 0.25f : 0.50f;
					const float beamSuperN = baySuperN * tribFactor + spandrelLoadN;
					uint32_t mid = 0u;
					const uint32_t bFlags = kMemberFlagIntact | kMemberFlagLoadBearing |
											( perimeterX ? kMemberFlagFacadePerimeter : 0u );
					const ArchitectureError err = addMember(
						gridIdx( s, ix, iy ), gridIdx( s, ix, iy + 1u ), RoleBeamLintel, spec.floorBeamMaterial,
						beamW, beamD, bFlags, 20u + s, static_cast<uint16_t>( s ), beamSuperN, mid );
					if ( err != ArchErrNone ) {
						return err;
					}
					emitMemberShape( rootShapeId, mid, kArchInvalidId, ShapeBeamPrism, 2u, 20u + s );
				}
			}

			// Floor diaphragm slabs spanning each bay.
			for ( uint32_t iy = 0u; iy < spec.baysY; ++iy ) {
				for ( uint32_t ix = 0u; ix < spec.baysX; ++ix ) {
					uint32_t mid = 0u;
					const ArchitectureError err = addMember(
						gridIdx( s, ix, iy ), gridIdx( s, ix + 1u, iy + 1u ), RoleFloorSlab,
						spec.floorBeamMaterial, 0.50f, 0.16f, kMemberFlagIntact | kMemberFlagLoadBearing,
						30u + s, static_cast<uint16_t>( s ), baySuperN * 0.50f, mid );
					if ( err != ArchErrNone ) {
						return err;
					}
					const float slabOrig[3]{ spec.originM[0] + static_cast<float>( ix ) * spec.baySpanX_m,
											 spec.originM[1] + static_cast<float>( iy ) * spec.baySpanY_m,
											 spec.originM[2] + static_cast<float>( s ) * spec.storyHeightM };
					const float slabSize[3]{ spec.baySpanX_m, spec.baySpanY_m, 0.16f };
					uint32_t sid = 0u;
					(void)pushShape( rootShapeId, mid, kArchInvalidId, slabOrig, slabSize, 0.0f, 0.0f,
									 static_cast<uint16_t>( s ), 2u, ShapeSlabPlate, RoleFloorSlab,
									 spec.floorBeamMaterial, 0u, 30u + s, sid );
				}
			}
		}

		// Step 5: Roof superstructure (pitched gable trusses or masonry barrel-vault ribs).
		const ArchitectureError roofErr = generateBuildingRoof( spec, rootShapeId, nx, ny, totalStories );
		if ( roofErr != ArchErrNone ) {
			return roofErr;
		}

		// Step 6: Connected interior floorplan (rooms, corridors, doorways, staircases, non-load-bearing
		// partitions).
		if ( spec.includeInteriorFloorplan ) {
			const ArchitectureError intErr =
				generateBuildingInterior( spec, rootShapeId, nx, ny, totalStories );
			if ( intErr != ArchErrNone ) {
				return intErr;
			}
		}

		(void)solveStaticEquilibrium();
		return ArchErrNone;
	}

	// ========================================================================
	// 2. Procedural Bridge Generator (Masonry Arch, Suspension, Pratt Truss)
	// ========================================================================
	[[nodiscard]] ArchitectureError generateBridge( const BridgeSpec& spec ) noexcept {
		if ( !config_.enabled ) {
			return ArchErrDisabled;
		}
		if ( !detail::isFinite3( spec.originM ) || !std::isfinite( spec.spanLengthM ) ||
			 !std::isfinite( spec.deckWidthM ) || !std::isfinite( spec.riseOrTowerHeightM ) ||
			 !std::isfinite( spec.deckElevationM ) || !std::isfinite( spec.liveTrafficLoadKPa ) ) {
			return ArchErrNonFiniteInput;
		}
		if ( spec.spanLengthM < 4.0f || spec.spanLengthM > 120.0f || spec.deckWidthM < 1.5f ||
			 spec.deckWidthM > 24.0f || spec.riseOrTowerHeightM < 1.0f || spec.deckElevationM < 1.5f ||
			 spec.segmentCount < 4u || spec.segmentCount > 32u || spec.spanCount < 1u || spec.spanCount > 4u ||
			 spec.liveTrafficLoadKPa < 0.0f ) {
			return ArchErrInvalidDimensions;
		}

		resetStructure( spec.structureId );

		ArchitectureError err = ArchErrNone;
		if ( spec.kind == BridgeMasonryArch ) {
			err = generateMasonryArchBridge( spec );
		} else if ( spec.kind == BridgeSuspension ) {
			err = generateSuspensionBridge( spec );
		} else {
			err = generatePrattTrussBridge( spec );
		}
		if ( err != ArchErrNone ) {
			return err;
		}
		(void)solveStaticEquilibrium();
		return ArchErrNone;
	}

	// ========================================================================
	// 3. Deterministic Street / Block / Alley / Sewer Network Generator
	// ========================================================================
	[[nodiscard]] ArchitectureError generateDistrictNetwork( const DistrictNetworkSpec& spec ) noexcept {
		if ( !config_.enabled ) {
			return ArchErrDisabled;
		}
		if ( !std::isfinite( spec.originM[0] ) || !std::isfinite( spec.originM[1] ) ||
			 !std::isfinite( spec.blockSizeX_m ) || !std::isfinite( spec.blockSizeY_m ) ||
			 !std::isfinite( spec.avenueWidthM ) || !std::isfinite( spec.sideStreetWidthM ) ||
			 !std::isfinite( spec.alleyWidthM ) ) {
			return ArchErrNonFiniteInput;
		}
		if ( spec.blocksX < 1u || spec.blocksX > 12u || spec.blocksY < 1u || spec.blocksY > 12u ||
			 spec.blockSizeX_m < 10.0f || spec.blockSizeY_m < 10.0f || spec.avenueWidthM < 3.0f ||
			 spec.sideStreetWidthM < 2.0f || spec.alleyWidthM < 1.2f ) {
			return ArchErrInvalidDimensions;
		}

		streetNodes_.clear();
		streetSegments_.clear();
		cityLots_.clear();

		const uint32_t gx = spec.blocksX + 1u;
		const uint32_t gy = spec.blocksY + 1u;
		const float jitterMaxX = spec.blockSizeX_m * 0.08f;
		const float jitterMaxY = spec.blockSizeY_m * 0.08f;

		auto surfNodeIdx = [&]( uint32_t ix, uint32_t iy ) noexcept -> uint32_t { return iy * gx + ix; };

		// Surface street intersections with deterministic seeded organic perturbation on interior junctions.
		for ( uint32_t iy = 0u; iy < gy; ++iy ) {
			for ( uint32_t ix = 0u; ix < gx; ++ix ) {
				if ( streetNodes_.size() >= config_.capacity.maxStreetNodes ) {
					return ArchErrCapacityExceeded;
				}
				const bool boundary = ( ix == 0u || ix == spec.blocksX || iy == 0u || iy == spec.blocksY );
				const uint32_t streamBase = ( iy * 64u + ix ) * 4u;
				const float jx =
					boundary ? 0.0f : archHashRange( spec.seed, streamBase + 0u, -jitterMaxX, jitterMaxX );
				const float jy =
					boundary ? 0.0f : archHashRange( spec.seed, streamBase + 1u, -jitterMaxY, jitterMaxY );
				StreetNetworkNode node{};
				node.nodeId = static_cast<uint32_t>( streetNodes_.size() );
				node.linkedSurfaceNodeId = kArchInvalidId;
				node.posM[0] = spec.originM[0] + static_cast<float>( ix ) * spec.blockSizeX_m + jx;
				node.posM[1] = spec.originM[1] + static_cast<float>( iy ) * spec.blockSizeY_m + jy;
				node.posM[2] = 0.0f;
				node.isSewer = 0u;
				node.isBoundary = boundary ? 1u : 0u;
				streetNodes_.push_back( node );
			}
		}

		auto addSeg = [&]( uint32_t a, uint32_t b, float widthM, float clearH, StreetSegmentKind kind,
						   uint32_t blockId, uint32_t& outSegId ) noexcept -> ArchitectureError {
			if ( streetSegments_.size() >= config_.capacity.maxStreetSegments ) {
				return ArchErrCapacityExceeded;
			}
			StreetNetworkSegment seg{};
			seg.segmentId = static_cast<uint32_t>( streetSegments_.size() );
			seg.nodeA = a;
			seg.nodeB = b;
			seg.lengthM = detail::dist3( streetNodes_[a].posM, streetNodes_[b].posM );
			seg.widthM = widthM;
			seg.clearanceHeightM = clearH;
			seg.kind = static_cast<uint8_t>( kind );
			seg.traversable = 1u;
			seg.blockId = blockId;
			streetSegments_.push_back( seg );
			streetNodes_[a].degree = static_cast<uint16_t>( streetNodes_[a].degree + 1u );
			streetNodes_[b].degree = static_cast<uint16_t>( streetNodes_[b].degree + 1u );
			outSegId = seg.segmentId;
			return ArchErrNone;
		};

		// Primary avenues (perimeter + central axes) and side streets.
		for ( uint32_t iy = 0u; iy < gy; ++iy ) {
			const bool isAve = ( iy == 0u || iy == spec.blocksY || iy == gy / 2u );
			for ( uint32_t ix = 0u; ix < spec.blocksX; ++ix ) {
				uint32_t segId = 0u;
				const ArchitectureError err =
					addSeg( surfNodeIdx( ix, iy ), surfNodeIdx( ix + 1u, iy ),
							isAve ? spec.avenueWidthM : spec.sideStreetWidthM, 12.0f,
							isAve ? StreetMainAvenue : StreetSideStreet, iy * spec.blocksX + ix, segId );
				if ( err != ArchErrNone ) {
					return err;
				}
			}
		}
		for ( uint32_t iy = 0u; iy < spec.blocksY; ++iy ) {
			for ( uint32_t ix = 0u; ix < gx; ++ix ) {
				const bool isAve = ( ix == 0u || ix == spec.blocksX || ix == gx / 2u );
				uint32_t segId = 0u;
				const ArchitectureError err =
					addSeg( surfNodeIdx( ix, iy ), surfNodeIdx( ix, iy + 1u ),
							isAve ? spec.avenueWidthM : spec.sideStreetWidthM, 12.0f,
							isAve ? StreetMainAvenue : StreetSideStreet, iy * spec.blocksX + ix, segId );
				if ( err != ArchErrNone ) {
					return err;
				}
			}
		}

		// Mid-block alleyways & buildable CityBlockLot parcels with deterministic building seeds.
		for ( uint32_t by = 0u; by < spec.blocksY; ++by ) {
			for ( uint32_t bx = 0u; bx < spec.blocksX; ++bx ) {
				const uint32_t blockId = by * spec.blocksX + bx;
				const uint32_t n00 = surfNodeIdx( bx, by );
				const uint32_t n10 = surfNodeIdx( bx + 1u, by );
				const uint32_t n01 = surfNodeIdx( bx, by + 1u );
				const uint32_t n11 = surfNodeIdx( bx + 1u, by + 1u );

				if ( streetNodes_.size() + 2u > config_.capacity.maxStreetNodes ) {
					return ArchErrCapacityExceeded;
				}
				const bool splitHoriz = ( archPcg32( spec.seed, 1000u + blockId ) & 1u ) == 0u;
				StreetNetworkNode alleyA{};
				alleyA.nodeId = static_cast<uint32_t>( streetNodes_.size() );
				StreetNetworkNode alleyB{};
				alleyB.nodeId = alleyA.nodeId + 1u;
				if ( splitHoriz ) {
					for ( int k = 0; k < 2; ++k ) {
						alleyA.posM[k] = 0.5f * ( streetNodes_[n00].posM[k] + streetNodes_[n01].posM[k] );
						alleyB.posM[k] = 0.5f * ( streetNodes_[n10].posM[k] + streetNodes_[n11].posM[k] );
					}
				} else {
					for ( int k = 0; k < 2; ++k ) {
						alleyA.posM[k] = 0.5f * ( streetNodes_[n00].posM[k] + streetNodes_[n10].posM[k] );
						alleyB.posM[k] = 0.5f * ( streetNodes_[n01].posM[k] + streetNodes_[n11].posM[k] );
					}
				}
				streetNodes_.push_back( alleyA );
				streetNodes_.push_back( alleyB );

				// Connect alley endpoints to flanking intersections + mid-block alley passage.
				uint32_t segId = 0u;
				ArchitectureError err = addSeg( alleyA.nodeId, alleyB.nodeId, spec.alleyWidthM, 4.0f,
												StreetAlleyway, blockId, segId );
				if ( err != ArchErrNone ) {
					return err;
				}
				err = addSeg( n00, alleyA.nodeId, spec.alleyWidthM, 4.0f, StreetAlleyway, blockId, segId );
				if ( err != ArchErrNone ) {
					return err;
				}
				err = addSeg( splitHoriz ? n10 : n01, alleyB.nodeId, spec.alleyWidthM, 4.0f, StreetAlleyway,
							  blockId, segId );
				if ( err != ArchErrNone ) {
					return err;
				}

				// Subdivide each block into 2 buildable lots flanking the alley.
				const float minX = std::min( streetNodes_[n00].posM[0], streetNodes_[n01].posM[0] ) +
								   spec.sideStreetWidthM * 0.5f;
				const float maxX = std::max( streetNodes_[n10].posM[0], streetNodes_[n11].posM[0] ) -
								   spec.sideStreetWidthM * 0.5f;
				const float minY = std::min( streetNodes_[n00].posM[1], streetNodes_[n10].posM[1] ) +
								   spec.sideStreetWidthM * 0.5f;
				const float maxY = std::max( streetNodes_[n01].posM[1], streetNodes_[n11].posM[1] ) -
								   spec.sideStreetWidthM * 0.5f;
				const float midX = 0.5f * ( minX + maxX );
				const float midY = 0.5f * ( minY + maxY );
				const float halfAlley = spec.alleyWidthM * 0.5f;

				for ( uint32_t sub = 0u; sub < 2u; ++sub ) {
					if ( cityLots_.size() >= config_.capacity.maxCityLots ) {
						break;
					}
					CityBlockLot lot{};
					lot.lotId = static_cast<uint32_t>( cityLots_.size() );
					lot.facingStreetSegmentId = blockId;
					if ( splitHoriz ) {
						lot.minX_m = minX;
						lot.maxX_m = maxX;
						lot.minY_m = ( sub == 0u ) ? minY : ( midY + halfAlley );
						lot.maxY_m = ( sub == 0u ) ? ( midY - halfAlley ) : maxY;
					} else {
						lot.minX_m = ( sub == 0u ) ? minX : ( midX + halfAlley );
						lot.maxX_m = ( sub == 0u ) ? ( midX - halfAlley ) : maxX;
						lot.minY_m = minY;
						lot.maxY_m = maxY;
					}
					const uint32_t lotHash = archPcg32( spec.seed, 5000u + lot.lotId * 7u );
					lot.buildingSeed = lotHash;
					lot.storyCount = static_cast<uint8_t>( 2u + ( lotHash % 3u ) );
					lot.roofKind = static_cast<uint8_t>( ( lotHash >> 4u ) % 3u );
					lot.primaryMaterial =
						( ( lotHash >> 8u ) & 1u ) == 0u ? ArchMatStoneMasonry : ArchMatReinforcedConcrete;
					cityLots_.push_back( lot );
				}
			}
		}

		// Subterranean sewer conduit network beneath main intersections linked by vertical manhole shafts.
		if ( spec.generateSewers ) {
			const uint32_t sewerBaseIdx = static_cast<uint32_t>( streetNodes_.size() );
			const float sewerZ = -config_.grammar.sewerDepthM;
			for ( uint32_t iy = 0u; iy < gy; ++iy ) {
				for ( uint32_t ix = 0u; ix < gx; ++ix ) {
					if ( streetNodes_.size() >= config_.capacity.maxStreetNodes ) {
						return ArchErrCapacityExceeded;
					}
					const uint32_t sIdx = surfNodeIdx( ix, iy );
					StreetNetworkNode sn{};
					sn.nodeId = static_cast<uint32_t>( streetNodes_.size() );
					sn.linkedSurfaceNodeId = sIdx;
					sn.posM[0] = streetNodes_[sIdx].posM[0];
					sn.posM[1] = streetNodes_[sIdx].posM[1];
					sn.posM[2] = sewerZ;
					sn.isSewer = 1u;
					sn.isBoundary = streetNodes_[sIdx].isBoundary;
					streetNodes_.push_back( sn );

					// Manhole access shaft connecting surface street junction to subterranean sewer node.
					if ( ( ( ix + iy ) & 1u ) == 0u ) {
						uint32_t shaftSegId = 0u;
						const ArchitectureError err =
							addSeg( sIdx, sn.nodeId, 1.2f, config_.grammar.sewerDepthM, StreetSewerManholeShaft,
									0u, shaftSegId );
						if ( err != ArchErrNone ) {
							return err;
						}
					}
				}
			}

			auto sewerIdx = [&]( uint32_t ix, uint32_t iy ) noexcept -> uint32_t {
				return sewerBaseIdx + iy * gx + ix;
			};
			for ( uint32_t iy = 0u; iy < gy; ++iy ) {
				for ( uint32_t ix = 0u; ix < spec.blocksX; ++ix ) {
					uint32_t segId = 0u;
					const ArchitectureError err = addSeg( sewerIdx( ix, iy ), sewerIdx( ix + 1u, iy ), 2.2f,
														  2.4f, StreetSewerConduit, 0u, segId );
					if ( err != ArchErrNone ) {
						return err;
					}
				}
			}
			for ( uint32_t iy = 0u; iy < spec.blocksY; ++iy ) {
				for ( uint32_t ix = 0u; ix < gx; ++ix ) {
					uint32_t segId = 0u;
					const ArchitectureError err = addSeg( sewerIdx( ix, iy ), sewerIdx( ix, iy + 1u ), 2.2f,
														  2.4f, StreetSewerConduit, 0u, segId );
					if ( err != ArchErrNone ) {
						return err;
					}
				}
			}
		}

		return ArchErrNone;
	}

	// ========================================================================
	// 4. Static Load-Path Equilibrium Solver & Progressive Collapse Cascades
	//    (Strictly ZERO steady-state heap allocations!)
	// ========================================================================
	[[nodiscard]] StructuralSolveSummary solveStaticEquilibrium() noexcept {
		if ( !config_.enabled ) {
			lastSummary_ = {};
			return lastSummary_;
		}
		lastSummary_ = runProgressiveCascade( CollapseCauseOverloadCascade );
		return lastSummary_;
	}

	// Removes a member (explosion, demolition, or ballistic severance) and immediately runs collapse cascade.
	[[nodiscard]] ArchitectureError removeMember( uint32_t memberId, CollapseCause cause,
												  StructuralSolveSummary& outSummary ) noexcept {
		if ( !config_.enabled ) {
			outSummary = {};
			return ArchErrDisabled;
		}
		if ( memberId >= members_.size() ) {
			return ArchErrMemberNotFound;
		}
		StructuralMember& m = members_[memberId];
		if ( ( m.flags & kMemberFlagIntact ) == 0u ) {
			outSummary = lastSummary_;
			return ArchErrNone;
		}

		const bool wasLoadBearing = ( m.flags & kMemberFlagLoadBearing ) != 0u;
		const bool wasKeystone = ( m.flags & kMemberFlagKeystone ) != 0u;

		m.integrity01 = 0.0f;
		m.flags &= ~kMemberFlagIntact;
		m.flags |= kMemberFlagRemovedExternally;
		m.failureMode = FailExternalRemoval;
		m.cascadeWave = 0u;

		const uint32_t eventsBeforeRemoval = static_cast<uint32_t>( collapseEvents_.size() );
		if ( wasLoadBearing ) {
			const CollapseCause primaryCause =
				wasKeystone ? CollapseCauseArchKeystoneLoss
							: ( cause == CollapseCauseNone ? CollapseCausePrimaryRemoval : cause );
			emitCollapseEvent( m, primaryCause, 0u, 0u );
		}

		const CollapseCause cascadeCause =
			wasKeystone ? CollapseCauseArchKeystoneLoss : CollapseCauseOverloadCascade;
		lastSummary_ = runProgressiveCascade( cascadeCause );
		lastSummary_.collapseEventsEmitted =
			static_cast<uint32_t>( collapseEvents_.size() ) - eventsBeforeRemoval;
		outSummary = lastSummary_;
		return ArchErrNone;
	}

	// Reduces a member's structural integrity (partial fracture/impact damage) and re-solves.
	[[nodiscard]] ArchitectureError applyDamage( uint32_t memberId, float damage01, CollapseCause cause,
												 StructuralSolveSummary& outSummary ) noexcept {
		if ( !config_.enabled ) {
			outSummary = {};
			return ArchErrDisabled;
		}
		if ( memberId >= members_.size() ) {
			return ArchErrMemberNotFound;
		}
		if ( !std::isfinite( damage01 ) || damage01 < 0.0f ) {
			return ArchErrNonFiniteInput;
		}
		StructuralMember& m = members_[memberId];
		if ( ( m.flags & kMemberFlagIntact ) == 0u ) {
			outSummary = lastSummary_;
			return ArchErrNone;
		}
		m.integrity01 = detail::clampF( m.integrity01 - damage01, 0.0f, 1.0f );
		if ( m.integrity01 <= 1.0e-5f ) {
			return removeMember( memberId, cause, outSummary );
		}
		lastSummary_ =
			runProgressiveCascade( cause == CollapseCauseNone ? CollapseCauseOverloadCascade : cause );
		outSummary = lastSummary_;
		return ArchErrNone;
	}

	// Applies DecayAndAgingDeformation stress concentration factor Kt >= 1.0 to a member and re-solves.
	[[nodiscard]] ArchitectureError applyDecayKt( uint32_t memberId, float ktMultiplier,
												  StructuralSolveSummary& outSummary ) noexcept {
		if ( !config_.enabled ) {
			outSummary = {};
			return ArchErrDisabled;
		}
		if ( memberId >= members_.size() ) {
			return ArchErrMemberNotFound;
		}
		if ( !std::isfinite( ktMultiplier ) || ktMultiplier < 0.0f ) {
			return ArchErrNonFiniteInput;
		}
		StructuralMember& m = members_[memberId];
		m.decayKtFactor =
			detail::clampF( ktMultiplier, config_.minKtWeakeningFactor, config_.maxKtWeakeningFactor );
		if ( m.decayKtFactor > 1.01f ) {
			m.flags |= kMemberFlagWeakenedByDecay;
		}
		lastSummary_ = runProgressiveCascade( CollapseCauseDecayKtWeakening );
		outSummary = lastSummary_;
		return ArchErrNone;
	}

	// Applies a localized DecayAndAgingDeformation Kt field to every member intersecting a world-space sphere.
	[[nodiscard]] ArchitectureError applyDecayKtInSphere( const float centerM[3], float radiusM,
														  float ktMultiplier, uint32_t& outAffectedMembers,
														  StructuralSolveSummary& outSummary ) noexcept {
		if ( !config_.enabled ) {
			outAffectedMembers = 0u;
			outSummary = {};
			return ArchErrDisabled;
		}
		if ( !detail::isFinite3( centerM ) || !std::isfinite( radiusM ) || radiusM <= 0.0f ||
			 !std::isfinite( ktMultiplier ) || ktMultiplier < 0.0f ) {
			return ArchErrNonFiniteInput;
		}
		const float clampedKt =
			detail::clampF( ktMultiplier, config_.minKtWeakeningFactor, config_.maxKtWeakeningFactor );
		uint32_t affected = 0u;
		for ( StructuralMember& m : members_ ) {
			if ( ( m.flags & kMemberFlagIntact ) == 0u ) {
				continue;
			}
			const float mid[3]{ 0.5f * ( m.startM[0] + m.endM[0] ), 0.5f * ( m.startM[1] + m.endM[1] ),
								0.5f * ( m.startM[2] + m.endM[2] ) };
			const float d = detail::dist3( centerM, mid );
			if ( d <= radiusM + 0.5f * m.lengthM ) {
				const float falloff =
					detail::clampF( 1.0f - ( d / ( radiusM + 0.5f * m.lengthM + 1e-4f ) ), 0.0f, 1.0f );
				const float localKt = 1.0f + ( clampedKt - 1.0f ) * ( 0.35f + 0.65f * falloff );
				if ( localKt > m.decayKtFactor ) {
					m.decayKtFactor = localKt;
					if ( m.decayKtFactor > 1.01f ) {
						m.flags |= kMemberFlagWeakenedByDecay;
					}
					++affected;
				}
			}
		}
		outAffectedMembers = affected;
		lastSummary_ = runProgressiveCascade( CollapseCauseDecayKtWeakening );
		outSummary = lastSummary_;
		return ArchErrNone;
	}

	// Applies a blast overpressure shock sphere, damaging/removing exposed members and triggering cascade.
	[[nodiscard]] ArchitectureError applyBlastImpulse( const float epicenterM[3], float blastRadiusM,
													   float peakOverpressurePa, uint32_t& outDamagedMembers,
													   StructuralSolveSummary& outSummary ) noexcept {
		if ( !config_.enabled ) {
			outDamagedMembers = 0u;
			outSummary = {};
			return ArchErrDisabled;
		}
		if ( !detail::isFinite3( epicenterM ) || !std::isfinite( blastRadiusM ) || blastRadiusM <= 0.0f ||
			 !std::isfinite( peakOverpressurePa ) || peakOverpressurePa < 0.0f ) {
			return ArchErrNonFiniteInput;
		}
		uint32_t damaged = 0u;
		for ( StructuralMember& m : members_ ) {
			if ( ( m.flags & kMemberFlagIntact ) == 0u ) {
				continue;
			}
			const float mid[3]{ 0.5f * ( m.startM[0] + m.endM[0] ), 0.5f * ( m.startM[1] + m.endM[1] ),
								0.5f * ( m.startM[2] + m.endM[2] ) };
			const float d = detail::dist3( epicenterM, mid );
			if ( d > blastRadiusM ) {
				continue;
			}
			const float atten = 1.0f - ( d / blastRadiusM );
			const float localPressurePa = peakOverpressurePa * atten * atten;
			const ArchitectureMaterialProps& mat =
				config_.material( static_cast<ArchitectureMaterialKind>( m.material ) );
			const float resistPa = std::max( 1.0e4f, mat.flexuralStrengthMPa * kArchStressToPa /
														 std::max( 1.0f, m.decayKtFactor ) );
			const float dmg = localPressurePa / resistPa;
			if ( dmg > 0.05f ) {
				m.integrity01 = detail::clampF( m.integrity01 - dmg, 0.0f, 1.0f );
				++damaged;
				if ( m.integrity01 <= 1.0e-5f ) {
					m.flags &= ~kMemberFlagIntact;
					m.flags |= kMemberFlagRemovedExternally;
					m.failureMode = FailExternalRemoval;
					m.cascadeWave = 0u;
					if ( ( m.flags & kMemberFlagLoadBearing ) != 0u ) {
						m.flags |= kMemberFlagFailed;
						emitCollapseEvent( m,
										   ( m.flags & kMemberFlagKeystone ) != 0u
											   ? CollapseCauseArchKeystoneLoss
											   : CollapseCauseBlastImpulse,
										   0u, 0u );
					}
				}
			}
		}
		outDamagedMembers = damaged;
		lastSummary_ = runProgressiveCascade( CollapseCauseBlastImpulse );
		outSummary = lastSummary_;
		return ArchErrNone;
	}

	// ========================================================================
	// 5. Zero-Alloc Traversability & Connectivity Verification Queries
	// ========================================================================
	[[nodiscard]] InteriorConnectivityReport verifyInteriorConnectivity() noexcept {
		InteriorConnectivityReport rep{};
		if ( !config_.enabled || rooms_.empty() ) {
			return rep;
		}
		const uint32_t nRooms = static_cast<uint32_t>( rooms_.size() );
		rep.totalRooms = nRooms;
		rep.totalPortals = static_cast<uint32_t>( portals_.size() );

		uint32_t entryRoom = kArchInvalidId;
		for ( uint32_t i = 0u; i < nRooms; ++i ) {
			roomVisited_[i] = 0u;
			rooms_[i].flags &= static_cast<uint8_t>( ~kRoomFlagReachable );
			rooms_[i].bfsDistanceFromEntry = kArchInvalidId;
			if ( ( rooms_[i].flags & kRoomFlagExteriorEntry ) != 0u && entryRoom == kArchInvalidId ) {
				entryRoom = i;
			}
		}
		for ( const ArchitecturalPortal& p : portals_ ) {
			if ( p.traversable != 0u ) {
				++rep.traversablePortals;
			}
		}
		if ( entryRoom == kArchInvalidId ) {
			return rep;
		}
		rep.exteriorEntryRoomId = entryRoom;

		uint32_t qHead = 0u;
		uint32_t qTail = 0u;
		roomVisited_[entryRoom] = 1u;
		rooms_[entryRoom].flags |= kRoomFlagReachable;
		rooms_[entryRoom].bfsDistanceFromEntry = 0u;
		roomQueue_[qTail++] = entryRoom;

		while ( qHead < qTail ) {
			const uint32_t u = roomQueue_[qHead++];
			const uint32_t dNext = rooms_[u].bfsDistanceFromEntry + 1u;
			for ( const ArchitecturalPortal& p : portals_ ) {
				if ( p.traversable == 0u ) {
					continue;
				}
				if ( p.widthM < config_.grammar.minDoorWidthM - 1.0e-4f ||
					 p.heightM < config_.grammar.minDoorHeightM - 1.0e-4f ) {
					continue;
				}
				uint32_t v = kArchInvalidId;
				if ( p.roomA == u && p.roomB < nRooms ) {
					v = p.roomB;
				} else if ( p.roomB == u && p.roomA < nRooms ) {
					v = p.roomA;
				}
				if ( v < nRooms && roomVisited_[v] == 0u ) {
					roomVisited_[v] = 1u;
					rooms_[v].flags |= kRoomFlagReachable;
					rooms_[v].bfsDistanceFromEntry = dNext;
					rep.maxBfsHops = std::max( rep.maxBfsHops, dNext );
					roomQueue_[qTail++] = v;
				}
			}
		}

		rep.reachableRooms = qTail;
		rep.allRoomsReachable = ( rep.reachableRooms == rep.totalRooms );
		return rep;
	}

	[[nodiscard]] StreetNetworkConnectivityReport verifyStreetConnectivity() noexcept {
		StreetNetworkConnectivityReport rep{};
		if ( !config_.enabled || streetNodes_.empty() ) {
			return rep;
		}
		const uint32_t nNodes = static_cast<uint32_t>( streetNodes_.size() );
		uint32_t firstSurface = kArchInvalidId;
		for ( uint32_t i = 0u; i < nNodes; ++i ) {
			streetVisited_[i] = 0u;
			if ( streetNodes_[i].isSewer == 0u ) {
				++rep.surfaceNodeCount;
				if ( firstSurface == kArchInvalidId ) {
					firstSurface = i;
				}
			} else {
				++rep.sewerNodeCount;
			}
		}
		for ( const StreetNetworkSegment& s : streetSegments_ ) {
			if ( s.kind == StreetSewerManholeShaft ) {
				++rep.manholeShaftCount;
			} else if ( s.kind == StreetAlleyway ) {
				++rep.alleyCount;
			}
		}
		rep.lotCount = static_cast<uint32_t>( cityLots_.size() );
		if ( firstSurface == kArchInvalidId ) {
			return rep;
		}

		uint32_t qHead = 0u;
		uint32_t qTail = 0u;
		streetVisited_[firstSurface] = 1u;
		streetQueue_[qTail++] = firstSurface;
		while ( qHead < qTail ) {
			const uint32_t u = streetQueue_[qHead++];
			for ( const StreetNetworkSegment& seg : streetSegments_ ) {
				if ( seg.traversable == 0u ) {
					continue;
				}
				uint32_t v = kArchInvalidId;
				if ( seg.nodeA == u ) {
					v = seg.nodeB;
				} else if ( seg.nodeB == u ) {
					v = seg.nodeA;
				}
				if ( v < nNodes && streetVisited_[v] == 0u ) {
					streetVisited_[v] = 1u;
					streetQueue_[qTail++] = v;
				}
			}
		}

		for ( uint32_t i = 0u; i < nNodes; ++i ) {
			if ( streetVisited_[i] != 0u ) {
				if ( streetNodes_[i].isSewer == 0u ) {
					++rep.reachableSurfaceNodes;
				} else {
					++rep.reachableSewerNodes;
				}
			}
		}
		rep.surfaceFullyConnected =
			( rep.surfaceNodeCount > 0u && rep.reachableSurfaceNodes == rep.surfaceNodeCount );
		rep.sewerConnectedToSurface =
			( rep.sewerNodeCount == 0u || rep.reachableSewerNodes == rep.sewerNodeCount );
		return rep;
	}

	// Deterministic 64-bit structural fingerprint for bit-exact seed reproducibility verification.
	[[nodiscard]] uint64_t computeDeterministicHash() const noexcept {
		uint64_t h = 0xcbf29ce484222325ull ^ static_cast<uint64_t>( structureId_ );
		auto mixU32 = [&]( uint32_t v ) noexcept {
			h ^= static_cast<uint64_t>( v );
			h *= 0x100000001b3ull;
		};
		auto mixF32 = [&]( float v ) noexcept { mixU32( std::bit_cast<uint32_t>( v ) ); };
		mixU32( static_cast<uint32_t>( nodes_.size() ) );
		mixU32( static_cast<uint32_t>( members_.size() ) );
		mixU32( static_cast<uint32_t>( rooms_.size() ) );
		mixU32( static_cast<uint32_t>( portals_.size() ) );
		mixU32( static_cast<uint32_t>( shapes_.size() ) );
		for ( const StructuralNode& n : nodes_ ) {
			mixU32( n.nodeId );
			mixF32( n.posM[0] );
			mixF32( n.posM[1] );
			mixF32( n.posM[2] );
			mixU32( n.flags );
		}
		for ( const StructuralMember& m : members_ ) {
			mixU32( m.memberId );
			mixU32( m.nodeA );
			mixU32( m.nodeB );
			mixU32( m.flags );
			mixU32( static_cast<uint32_t>( m.role ) | ( static_cast<uint32_t>( m.material ) << 8u ) );
			mixF32( m.lengthM );
			mixF32( m.areaM2 );
			mixF32( m.utilization );
		}
		for ( const ArchitecturalRoom& r : rooms_ ) {
			mixU32( r.roomId );
			mixU32( r.kind );
			mixF32( r.minM[0] );
			mixF32( r.minM[1] );
			mixF32( r.maxM[0] );
			mixF32( r.maxM[1] );
		}
		for ( const ArchitecturalPortal& p : portals_ ) {
			mixU32( p.portalId );
			mixU32( p.roomA );
			mixU32( p.roomB );
			mixF32( p.widthM );
			mixF32( p.heightM );
		}
		for ( const StreetNetworkSegment& s : streetSegments_ ) {
			mixU32( s.segmentId );
			mixU32( s.nodeA );
			mixU32( s.nodeB );
			mixF32( s.lengthM );
			mixU32( s.kind );
		}
		return h;
	}

private:
	void clearAllState() noexcept {
		nodes_.clear();
		members_.clear();
		rooms_.clear();
		portals_.clear();
		shapes_.clear();
		streetNodes_.clear();
		streetSegments_.clear();
		cityLots_.clear();
		collapseEvents_.clear();
		lastSummary_ = {};
		structureId_ = 0u;
		nextIslandId_ = 1u;
	}

	void releaseBuffers() noexcept {
		std::vector<StructuralNode>().swap( nodes_ );
		std::vector<StructuralMember>().swap( members_ );
		std::vector<ArchitecturalRoom>().swap( rooms_ );
		std::vector<ArchitecturalPortal>().swap( portals_ );
		std::vector<ArchitecturalShapeCell>().swap( shapes_ );
		std::vector<StreetNetworkNode>().swap( streetNodes_ );
		std::vector<StreetNetworkSegment>().swap( streetSegments_ );
		std::vector<CityBlockLot>().swap( cityLots_ );
		std::vector<StructuralCollapseEvent>().swap( collapseEvents_ );
		std::vector<uint32_t>().swap( adjHead_ );
		std::vector<uint32_t>().swap( adjMember_ );
		std::vector<uint32_t>().swap( adjNeighbor_ );
		std::vector<uint32_t>().swap( adjCursor_ );
		std::vector<uint8_t>().swap( nodeGroundedReachable_ );
		std::vector<uint8_t>().swap( nodeHasVerticalSupport_ );
		std::vector<uint32_t>().swap( nodeSupportDist_ );
		std::vector<uint32_t>().swap( nodeSupportRoot_ );
		std::vector<float>().swap( nodeVerticalLoadN_ );
		std::vector<uint8_t>().swap( nodeVisited_ );
		std::vector<uint32_t>().swap( bfsQueue_ );
		std::vector<uint32_t>().swap( sortedNodes_ );
		std::vector<uint16_t>().swap( memberIsland_ );
		std::vector<uint32_t>().swap( groupIds_ );
		std::vector<uint8_t>().swap( groupClosed_ );
		std::vector<uint8_t>().swap( groupKind_ );
		std::vector<float>().swap( groupLoadN_ );
		std::vector<float>().swap( groupSpanM_ );
		std::vector<float>().swap( groupRiseM_ );
		std::vector<float>().swap( groupCenterX_ );
		std::vector<float>().swap( groupCenterY_ );
		std::vector<float>().swap( groupMinX_ );
		std::vector<float>().swap( groupMaxX_ );
		std::vector<float>().swap( groupMinZ_ );
		std::vector<float>().swap( groupMaxZ_ );
		std::vector<uint8_t>().swap( roomVisited_ );
		std::vector<uint32_t>().swap( roomQueue_ );
		std::vector<uint8_t>().swap( streetVisited_ );
		std::vector<uint32_t>().swap( streetQueue_ );
	}

	void reserveBuffers() {
		const auto& c = config_.capacity;
		nodes_.reserve( c.maxNodes );
		members_.reserve( c.maxMembers );
		rooms_.reserve( c.maxRooms );
		portals_.reserve( c.maxPortals );
		shapes_.reserve( c.maxShapes );
		streetNodes_.reserve( c.maxStreetNodes );
		streetSegments_.reserve( c.maxStreetSegments );
		cityLots_.reserve( c.maxCityLots );
		collapseEvents_.reserve( c.maxCollapseEvents );

		adjHead_.assign( c.maxNodes + 1u, 0u );
		adjMember_.assign( c.maxMembers * 2u, 0u );
		adjNeighbor_.assign( c.maxMembers * 2u, 0u );
		adjCursor_.assign( c.maxNodes, 0u );
		nodeGroundedReachable_.assign( c.maxNodes, 0u );
		nodeHasVerticalSupport_.assign( c.maxNodes, 0u );
		nodeSupportDist_.assign( c.maxNodes, kArchInvalidId );
		nodeSupportRoot_.assign( c.maxNodes, kArchInvalidId );
		nodeVerticalLoadN_.assign( c.maxNodes, 0.0f );
		nodeVisited_.assign( c.maxNodes, 0u );
		bfsQueue_.assign( c.maxNodes, 0u );
		sortedNodes_.assign( c.maxNodes, 0u );
		memberIsland_.assign( c.maxMembers, 0u );

		const uint32_t maxGroups = std::max<uint32_t>( 64u, c.maxMembers / 2u );
		groupIds_.assign( maxGroups, 0u );
		groupClosed_.assign( maxGroups, 0u );
		groupKind_.assign( maxGroups, 0u );
		groupLoadN_.assign( maxGroups, 0.0f );
		groupSpanM_.assign( maxGroups, 0.0f );
		groupRiseM_.assign( maxGroups, 0.0f );
		groupCenterX_.assign( maxGroups, 0.0f );
		groupCenterY_.assign( maxGroups, 0.0f );
		groupMinX_.assign( maxGroups, 0.0f );
		groupMaxX_.assign( maxGroups, 0.0f );
		groupMinZ_.assign( maxGroups, 0.0f );
		groupMaxZ_.assign( maxGroups, 0.0f );

		roomVisited_.assign( c.maxRooms, 0u );
		roomQueue_.assign( c.maxRooms, 0u );
		streetVisited_.assign( c.maxStreetNodes, 0u );
		streetQueue_.assign( c.maxStreetNodes, 0u );
	}

	[[nodiscard]] ArchitectureError pushShape( uint32_t parentShapeId, uint32_t memberId, uint32_t roomId,
											   const float originM[3], const float sizeM[3], float yawRad,
											   float pitchRad, uint16_t storyIndex, uint16_t depth,
											   ShapePrimitiveKind prim, StructuralRole role,
											   ArchitectureMaterialKind mat, uint8_t flags, uint32_t groupId,
											   uint32_t& outShapeId ) noexcept {
		if ( shapes_.size() >= config_.capacity.maxShapes ) {
			outShapeId = kArchInvalidId;
			return ArchErrCapacityExceeded;
		}
		ArchitecturalShapeCell s{};
		s.shapeId = static_cast<uint32_t>( shapes_.size() );
		s.parentShapeId = parentShapeId;
		s.memberId = memberId;
		s.roomId = roomId;
		for ( int k = 0; k < 3; ++k ) {
			s.originM[k] = originM[k];
			s.sizeM[k] = sizeM[k];
		}
		s.yawRad = yawRad;
		s.pitchRad = pitchRad;
		s.storyIndex = storyIndex;
		s.grammarDepth = depth;
		s.primitiveKind = static_cast<uint8_t>( prim );
		s.role = static_cast<uint8_t>( role );
		s.material = static_cast<uint8_t>( mat );
		s.flags = flags;
		s.groupId = groupId;
		shapes_.push_back( s );
		outShapeId = s.shapeId;
		return ArchErrNone;
	}

	void emitMemberShape( uint32_t parentShapeId, uint32_t memberId, uint32_t roomId, ShapePrimitiveKind prim,
						  uint16_t depth, uint32_t groupId ) noexcept {
		if ( memberId >= members_.size() || shapes_.size() >= config_.capacity.maxShapes ) {
			return;
		}
		const StructuralMember& m = members_[memberId];
		const float mid[3]{ 0.5f * ( m.startM[0] + m.endM[0] ), 0.5f * ( m.startM[1] + m.endM[1] ),
							0.5f * ( m.startM[2] + m.endM[2] ) };
		const float dx = m.endM[0] - m.startM[0];
		const float dy = m.endM[1] - m.startM[1];
		const float dz = m.endM[2] - m.startM[2];
		const float horiz = std::sqrt( dx * dx + dy * dy );
		const float yaw = ( horiz > 1.0e-4f ) ? std::atan2( dy, dx ) : 0.0f;
		const float pitch = std::atan2( dz, std::max( 1.0e-4f, horiz ) );
		const float size[3]{ m.lengthM, m.widthM, m.depthM };
		uint32_t sid = 0u;
		(void)pushShape( parentShapeId, memberId, roomId, mid, size, yaw, pitch, m.storyIndex, depth, prim,
						 static_cast<StructuralRole>( m.role ),
						 static_cast<ArchitectureMaterialKind>( m.material ), 0u, groupId, sid );
	}

	[[nodiscard]] ArchitectureError generateBuildingRoof( const BuildingSpec& spec, uint32_t rootShapeId,
														  uint32_t nx, uint32_t ny,
														  uint32_t totalStories ) noexcept {
		auto gridIdx = [&]( uint32_t s, uint32_t ix, uint32_t iy ) noexcept -> uint32_t {
			return ( s * ny + iy ) * nx + ix;
		};
		const float totalW = static_cast<float>( spec.baysX ) * spec.baySpanX_m;
		const float topZ = spec.originM[2] + static_cast<float>( totalStories ) * spec.storyHeightM;

		if ( spec.roofKind == RoofFlatParapet ) {
			return ArchErrNone;
		}

		if ( spec.roofKind == RoofBarrelVault ) {
			// Segmented masonry barrel-vault arch ribs across X at every Y frame line.
			const uint32_t segs = 5u;
			const uint32_t midSeg = segs / 2u;
			const float rise = std::max( 1.4f, totalW * 0.25f );
			for ( uint32_t iy = 0u; iy < ny; ++iy ) {
				const float y = spec.originM[1] + static_cast<float>( iy ) * spec.baySpanY_m;
				const uint32_t groupId = 60u + iy;
				uint32_t prevNode = gridIdx( totalStories, 0u, iy );
				nodes_[prevNode].flags |= kNodeFlagArchSpringing;
				const uint32_t endNode = gridIdx( totalStories, spec.baysX, iy );
				nodes_[endNode].flags |= kNodeFlagArchSpringing;

				for ( uint32_t i = 0u; i < segs; ++i ) {
					uint32_t nextNode = endNode;
					if ( i + 1u < segs ) {
						const float t = static_cast<float>( i + 1u ) / static_cast<float>( segs );
						const float pos[3]{ spec.originM[0] + t * totalW, y,
											topZ + 4.0f * rise * t * ( 1.0f - t ) };
						const uint16_t extra =
							( i == midSeg || i + 1u == midSeg ) ? kNodeFlagArchCrown : kNodeFlagNone;
						const ArchitectureError err = addNode(
							pos, false, static_cast<uint16_t>( totalStories + 1u ), 0.0f, extra, nextNode );
						if ( err != ArchErrNone ) {
							return err;
						}
					}
					const bool isKey = ( i == midSeg );
					const uint32_t flags = kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagArchRing |
										   kMemberFlagCompressionPreferred |
										   ( isKey ? kMemberFlagKeystone : 0u );
					uint32_t mid = 0u;
					const ArchitectureError err = addMember(
						prevNode, nextNode, isKey ? RoleArchKeystone : RoleArchVoussoir, spec.primaryMaterial,
						0.45f, 0.35f, flags, groupId, static_cast<uint16_t>( totalStories ), 1200.0f, mid );
					if ( err != ArchErrNone ) {
						return err;
					}
					emitMemberShape( rootShapeId, mid, kArchInvalidId, ShapeArchVoussoirWedge, 3u, groupId );
					prevNode = nextNode;
				}
			}
			return ArchErrNone;
		}

		// RoofPitchedGable: ridge nodes + paired rafters sloping cleanly to exterior eaves columns.
		const float pitchRad = config_.grammar.roofPitchDeg * ( kArchPi / 180.0f );
		const float ridgeZ = topZ + ( totalW * 0.5f ) * std::tan( pitchRad );
		const float ridgeX = spec.originM[0] + totalW * 0.5f;
		const float rafterTribN =
			config_.grammar.roofLiveLoadKPa * 1000.0f * ( totalW * 0.5f ) * spec.baySpanY_m * 0.5f;

		uint32_t prevRidge = kArchInvalidId;
		for ( uint32_t iy = 0u; iy < ny; ++iy ) {
			const float y = spec.originM[1] + static_cast<float>( iy ) * spec.baySpanY_m;
			const float ridgePos[3]{ ridgeX, y, ridgeZ };
			uint32_t ridgeNode = 0u;
			const ArchitectureError nErr = addNode( ridgePos, false, static_cast<uint16_t>( totalStories + 1u ),
													0.0f, kNodeFlagRoofRidge, ridgeNode );
			if ( nErr != ArchErrNone ) {
				return nErr;
			}
			// Left & right sloped rafters from ridge to eaves nodes.
			const uint32_t leftEave = gridIdx( totalStories, 0u, iy );
			const uint32_t rightEave = gridIdx( totalStories, spec.baysX, iy );
			uint32_t midL = 0u;
			uint32_t midR = 0u;
			const ArchitectureError eL =
				addMember( leftEave, ridgeNode, RoleRoofTruss, spec.floorBeamMaterial, 0.16f, 0.24f,
						   kMemberFlagIntact | kMemberFlagLoadBearing, 50u,
						   static_cast<uint16_t>( totalStories ), rafterTribN, midL );
			if ( eL != ArchErrNone ) {
				return eL;
			}
			const ArchitectureError eR =
				addMember( rightEave, ridgeNode, RoleRoofTruss, spec.floorBeamMaterial, 0.16f, 0.24f,
						   kMemberFlagIntact | kMemberFlagLoadBearing, 50u,
						   static_cast<uint16_t>( totalStories ), rafterTribN, midR );
			if ( eR != ArchErrNone ) {
				return eR;
			}
			emitMemberShape( rootShapeId, midL, kArchInvalidId, ShapeGableRoofPrism, 3u, 50u );
			emitMemberShape( rootShapeId, midR, kArchInvalidId, ShapeGableRoofPrism, 3u, 50u );

			// Ridge purlin beam connecting ridge nodes along Y.
			if ( prevRidge != kArchInvalidId ) {
				uint32_t midP = 0u;
				const ArchitectureError eP =
					addMember( prevRidge, ridgeNode, RoleBeamLintel, spec.floorBeamMaterial, 0.14f, 0.22f,
							   kMemberFlagIntact | kMemberFlagLoadBearing, 50u,
							   static_cast<uint16_t>( totalStories ), 800.0f, midP );
				if ( eP != ArchErrNone ) {
					return eP;
				}
				emitMemberShape( rootShapeId, midP, kArchInvalidId, ShapeBeamPrism, 3u, 50u );
			}
			prevRidge = ridgeNode;
		}
		return ArchErrNone;
	}

	[[nodiscard]] ArchitectureError generateBuildingInterior( const BuildingSpec& spec, uint32_t rootShapeId,
															  uint32_t nx, uint32_t ny,
															  uint32_t totalStories ) noexcept {
		auto gridIdx = [&]( uint32_t s, uint32_t ix, uint32_t iy ) noexcept -> uint32_t {
			return ( s * ny + iy ) * nx + ix;
		};
		auto roomIdx = [&]( uint32_t s, uint32_t bx, uint32_t by ) noexcept -> uint32_t {
			return ( s * spec.baysY + by ) * spec.baysX + bx;
		};

		const uint32_t stairBx = spec.baysX > 1u ? ( spec.baysX - 1u ) : 0u;
		const uint32_t stairBy = 0u;
		const float doorW = std::max( config_.grammar.minDoorWidthM + 0.15f, 1.05f );
		const float doorH = std::max( config_.grammar.minDoorHeightM + 0.10f, 2.20f );

		// Create rooms on every story.
		for ( uint32_t s = 0u; s < totalStories; ++s ) {
			const float z0 = spec.originM[2] + static_cast<float>( s ) * spec.storyHeightM;
			const float z1 = z0 + spec.storyHeightM;
			for ( uint32_t by = 0u; by < spec.baysY; ++by ) {
				for ( uint32_t bx = 0u; bx < spec.baysX; ++bx ) {
					if ( rooms_.size() >= config_.capacity.maxRooms ) {
						return ArchErrCapacityExceeded;
					}
					ArchitecturalRoom r{};
					r.roomId = static_cast<uint32_t>( rooms_.size() );
					r.storyIndex = static_cast<uint16_t>( s );
					r.minM[0] = spec.originM[0] + static_cast<float>( bx ) * spec.baySpanX_m;
					r.minM[1] = spec.originM[1] + static_cast<float>( by ) * spec.baySpanY_m;
					r.minM[2] = z0;
					r.maxM[0] = r.minM[0] + spec.baySpanX_m;
					r.maxM[1] = r.minM[1] + spec.baySpanY_m;
					r.maxM[2] = z1;
					r.floorAreaM2 = spec.baySpanX_m * spec.baySpanY_m;

					const bool isEntry = ( s == 0u && bx == 0u && by == 0u );
					const bool isStair = ( totalStories > 1u && bx == stairBx && by == stairBy );
					const bool isCorridor = ( spec.baysX >= 3u && bx == spec.baysX / 2u ) ||
											( spec.baysY >= 3u && by == spec.baysY / 2u );

					if ( isEntry ) {
						r.kind = RoomEntryHall;
						r.flags |= kRoomFlagExteriorEntry;
					} else if ( isStair ) {
						r.kind = RoomStairwell;
						r.flags |= kRoomFlagHasStair;
					} else if ( isCorridor ) {
						r.kind = RoomCorridor;
					} else {
						const uint32_t pick = archPcg32( spec.seed, 2000u + r.roomId * 13u ) % 3u;
						r.kind = static_cast<uint8_t>(
							pick == 0u ? RoomLivingRoom : ( pick == 1u ? RoomChamber : RoomGallery ) );
					}
					if ( isEntry && totalStories > 1u && spec.baysX == 1u && spec.baysY == 1u ) {
						r.flags |= kRoomFlagHasStair;
					}
					rooms_.push_back( r );
				}
			}
		}

		// Exterior front entrance doorway portal into Room 0 (EntryHall).
		if ( portals_.size() < config_.capacity.maxPortals ) {
			ArchitecturalPortal extDoor{};
			extDoor.portalId = static_cast<uint32_t>( portals_.size() );
			extDoor.roomA = kArchExteriorRoomId;
			extDoor.roomB = 0u;
			extDoor.posM[0] = spec.originM[0] + 0.5f * spec.baySpanX_m;
			extDoor.posM[1] = spec.originM[1];
			extDoor.posM[2] = spec.originM[2];
			extDoor.widthM = doorW;
			extDoor.heightM = doorH;
			extDoor.storyA = 0u;
			extDoor.storyB = 0u;
			extDoor.kind = PortalExteriorDoor;
			extDoor.traversable = 1u;
			portals_.push_back( extDoor );
			rooms_[0].portalCount += 1u;
		}

		// Interior partitions (strictly NON-load-bearing!) and guaranteed-connected doorways on every story.
		for ( uint32_t s = 0u; s < totalStories; ++s ) {
			const float zFloor = spec.originM[2] + static_cast<float>( s ) * spec.storyHeightM;

			// X-adjacent rooms (shared Y-aligned partition wall at ix = bx + 1).
			for ( uint32_t by = 0u; by < spec.baysY; ++by ) {
				for ( uint32_t bx = 0u; bx + 1u < spec.baysX; ++bx ) {
					uint32_t partMemberId = kArchInvalidId;
					if ( spec.includeNonLoadBearingPartitions ) {
						const ArchitectureError pErr = addMember(
							gridIdx( s, bx + 1u, by ), gridIdx( s, bx + 1u, by + 1u ), RolePartitionWall,
							ArchMatPlasterPartition, 0.12f, spec.storyHeightM * 0.85f, kMemberFlagIntact,
							80u + s, static_cast<uint16_t>( s ), 0.0f, partMemberId );
						if ( pErr != ArchErrNone ) {
							return pErr;
						}
						emitMemberShape( rootShapeId, partMemberId, roomIdx( s, bx, by ), ShapeBox, 3u,
										 80u + s );
					}
					if ( portals_.size() < config_.capacity.maxPortals ) {
						ArchitecturalPortal dp{};
						dp.portalId = static_cast<uint32_t>( portals_.size() );
						dp.roomA = roomIdx( s, bx, by );
						dp.roomB = roomIdx( s, bx + 1u, by );
						dp.associatedMemberId = partMemberId;
						dp.posM[0] = spec.originM[0] + static_cast<float>( bx + 1u ) * spec.baySpanX_m;
						dp.posM[1] = spec.originM[1] + ( static_cast<float>( by ) + 0.5f ) * spec.baySpanY_m;
						dp.posM[2] = zFloor;
						dp.widthM = doorW;
						dp.heightM = doorH;
						dp.storyA = static_cast<uint16_t>( s );
						dp.storyB = static_cast<uint16_t>( s );
						dp.kind = PortalInteriorDoorway;
						dp.traversable = 1u;
						portals_.push_back( dp );
						rooms_[dp.roomA].portalCount += 1u;
						rooms_[dp.roomB].portalCount += 1u;
					}
				}
			}

			// Y-adjacent rooms (shared X-aligned partition wall at iy = by + 1).
			for ( uint32_t by = 0u; by + 1u < spec.baysY; ++by ) {
				for ( uint32_t bx = 0u; bx < spec.baysX; ++bx ) {
					uint32_t partMemberId = kArchInvalidId;
					if ( spec.includeNonLoadBearingPartitions ) {
						const ArchitectureError pErr = addMember(
							gridIdx( s, bx, by + 1u ), gridIdx( s, bx + 1u, by + 1u ), RolePartitionWall,
							ArchMatPlasterPartition, 0.12f, spec.storyHeightM * 0.85f, kMemberFlagIntact,
							80u + s, static_cast<uint16_t>( s ), 0.0f, partMemberId );
						if ( pErr != ArchErrNone ) {
							return pErr;
						}
						emitMemberShape( rootShapeId, partMemberId, roomIdx( s, bx, by ), ShapeBox, 3u,
										 80u + s );
					}
					if ( portals_.size() < config_.capacity.maxPortals ) {
						ArchitecturalPortal dp{};
						dp.portalId = static_cast<uint32_t>( portals_.size() );
						dp.roomA = roomIdx( s, bx, by );
						dp.roomB = roomIdx( s, bx, by + 1u );
						dp.associatedMemberId = partMemberId;
						dp.posM[0] = spec.originM[0] + ( static_cast<float>( bx ) + 0.5f ) * spec.baySpanX_m;
						dp.posM[1] = spec.originM[1] + static_cast<float>( by + 1u ) * spec.baySpanY_m;
						dp.posM[2] = zFloor;
						dp.widthM = doorW;
						dp.heightM = doorH;
						dp.storyA = static_cast<uint16_t>( s );
						dp.storyB = static_cast<uint16_t>( s );
						dp.kind = PortalInteriorDoorway;
						dp.traversable = 1u;
						portals_.push_back( dp );
						rooms_[dp.roomA].portalCount += 1u;
						rooms_[dp.roomB].portalCount += 1u;
					}
				}
			}

			// Staircase flight connecting story s to story s + 1 in the stairwell bay.
			if ( s + 1u < totalStories ) {
				uint32_t stairMemberId = kArchInvalidId;
				const ArchitectureError stErr =
					addMember( gridIdx( s, stairBx, stairBy ), gridIdx( s + 1u, stairBx + 1u, stairBy ),
							   RoleStaircaseFlight, spec.floorBeamMaterial, 1.15f, 0.18f, kMemberFlagIntact,
							   90u + s, static_cast<uint16_t>( s ), 0.0f, stairMemberId );
				if ( stErr != ArchErrNone ) {
					return stErr;
				}
				emitMemberShape( rootShapeId, stairMemberId, roomIdx( s, stairBx, stairBy ), ShapeStairFlight,
								 3u, 90u + s );

				if ( portals_.size() < config_.capacity.maxPortals ) {
					ArchitecturalPortal sp{};
					sp.portalId = static_cast<uint32_t>( portals_.size() );
					sp.roomA = roomIdx( s, stairBx, stairBy );
					sp.roomB = roomIdx( s + 1u, stairBx, stairBy );
					sp.associatedMemberId = stairMemberId;
					sp.posM[0] = spec.originM[0] + ( static_cast<float>( stairBx ) + 0.5f ) * spec.baySpanX_m;
					sp.posM[1] = spec.originM[1] + ( static_cast<float>( stairBy ) + 0.5f ) * spec.baySpanY_m;
					sp.posM[2] = zFloor + 0.5f * spec.storyHeightM;
					sp.widthM = std::max( config_.grammar.minDoorWidthM, 1.15f );
					sp.heightM = std::max( config_.grammar.minDoorHeightM, 2.30f );
					sp.storyA = static_cast<uint16_t>( s );
					sp.storyB = static_cast<uint16_t>( s + 1u );
					sp.kind = PortalStairConnection;
					sp.traversable = 1u;
					portals_.push_back( sp );
					rooms_[sp.roomA].portalCount += 1u;
					rooms_[sp.roomB].portalCount += 1u;
				}
			}

			// Facade window openings on south/north exterior walls (non-traversable openings).
			if ( spec.includeOpenings ) {
				for ( uint32_t bx = 0u; bx < spec.baysX; ++bx ) {
					if ( s == 0u && bx == 0u ) {
						continue; // South wall of entry bay has exterior door.
					}
					if ( portals_.size() < config_.capacity.maxPortals ) {
						ArchitecturalPortal wp{};
						wp.portalId = static_cast<uint32_t>( portals_.size() );
						wp.roomA = roomIdx( s, bx, 0u );
						wp.roomB = kArchExteriorRoomId;
						wp.posM[0] = spec.originM[0] + ( static_cast<float>( bx ) + 0.5f ) * spec.baySpanX_m;
						wp.posM[1] = spec.originM[1];
						wp.posM[2] = zFloor + 0.95f;
						wp.widthM = 1.2f;
						wp.heightM = 1.4f;
						wp.sillHeightM = 0.95f;
						wp.storyA = static_cast<uint16_t>( s );
						wp.storyB = static_cast<uint16_t>( s );
						wp.kind = PortalWindowOpening;
						wp.traversable = 0u;
						portals_.push_back( wp );
						rooms_[wp.roomA].flags |= kRoomFlagHasWindow;
					}
				}
			}
		}

		const InteriorConnectivityReport rep = verifyInteriorConnectivity();
		return rep.allRoomsReachable ? ArchErrNone : ArchErrDisconnectedInterior;
	}

	[[nodiscard]] ArchitectureError generateMasonryArchBridge( const BridgeSpec& spec ) noexcept {
		// Enforce odd segment count >= 5 so every arch span has a unique central keystone.
		uint32_t segs = spec.segmentCount < 5u ? 5u : spec.segmentCount;
		if ( ( segs & 1u ) == 0u ) {
			segs += 1u;
		}
		const uint32_t midSeg = segs / 2u;
		const float rise = spec.riseOrTowerHeightM;
		const float deckZ = std::max( spec.deckElevationM, rise + 0.65f );
		const float ringThickness = std::max( 0.45f, spec.spanLengthM * 0.055f );
		const float deckDepth = 0.45f;
		const float segLen = spec.spanLengthM / static_cast<float>( segs );
		const float segTrafficLoadN = spec.liveTrafficLoadKPa * 1000.0f * spec.deckWidthM * segLen;

		for ( uint32_t span = 0u; span < spec.spanCount; ++span ) {
			const float x0 = spec.originM[0] + static_cast<float>( span ) * spec.spanLengthM;
			const uint32_t groupId = 100u + span;

			uint32_t archNodes[36]{};
			uint32_t deckNodes[36]{};

			for ( uint32_t i = 0u; i <= segs; ++i ) {
				const float t = static_cast<float>( i ) / static_cast<float>( segs );
				const float x = x0 + t * spec.spanLengthM;
				const float zArch = spec.originM[2] + 4.0f * rise * t * ( 1.0f - t );
				const bool isSpringing = ( i == 0u || i == segs );
				const bool isCrown = ( i == midSeg || i == midSeg + 1u );
				const float aPos[3]{ x, spec.originM[1], zArch };
				const uint16_t aFlags = static_cast<uint16_t>( ( isSpringing ? kNodeFlagArchSpringing : 0u ) |
															   ( isCrown ? kNodeFlagArchCrown : 0u ) );
				const ArchitectureError aErr = addNode( aPos, isSpringing, 0u, 0.0f, aFlags, archNodes[i] );
				if ( aErr != ArchErrNone ) {
					return aErr;
				}
				const float dPos[3]{ x, spec.originM[1], spec.originM[2] + deckZ };
				const ArchitectureError dErr =
					addNode( dPos, false, 1u, 0.0f, kNodeFlagDeckNode, deckNodes[i] );
				if ( dErr != ArchErrNone ) {
					return dErr;
				}
			}

			// Arch ring voussoirs + central keystone.
			for ( uint32_t i = 0u; i < segs; ++i ) {
				const bool isKey = ( i == midSeg );
				const uint32_t flags = kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagArchRing |
									   kMemberFlagCompressionPreferred | ( isKey ? kMemberFlagKeystone : 0u );
				uint32_t mid = 0u;
				const ArchitectureError err =
					addMember( archNodes[i], archNodes[i + 1u], isKey ? RoleArchKeystone : RoleArchVoussoir,
							   spec.primaryMaterial, spec.deckWidthM, ringThickness, flags, groupId, 0u, 0.0f,
							   mid, i, segs );
				if ( err != ArchErrNone ) {
					return err;
				}
				emitMemberShape( kArchInvalidId, mid, kArchInvalidId, ShapeArchVoussoirWedge, 1u, groupId );
			}

			// Spandrel vertical compression piers transferring deck loads onto arch ring and abutments.
			for ( uint32_t i = 0u; i <= segs; ++i ) {
				const bool isAbutment = ( i == 0u || i == segs );
				const float pierDepth = isAbutment ? 0.85f : 0.42f;
				uint32_t mid = 0u;
				const ArchitectureError err = addMember(
					archNodes[i], deckNodes[i], RoleColumnPier, spec.primaryMaterial, spec.deckWidthM,
					pierDepth, kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagCompressionPreferred,
					groupId, 0u, 0.0f, mid );
				if ( err != ArchErrNone ) {
					return err;
				}
				emitMemberShape( kArchInvalidId, mid, kArchInvalidId, ShapeColumnPrism, 1u, groupId );
			}

			// Roadway deck beams spanning between spandrel piers.
			for ( uint32_t i = 0u; i < segs; ++i ) {
				uint32_t mid = 0u;
				const ArchitectureError err =
					addMember( deckNodes[i], deckNodes[i + 1u], RoleBeamLintel, spec.primaryMaterial,
							   spec.deckWidthM, deckDepth, kMemberFlagIntact | kMemberFlagLoadBearing, groupId,
							   1u, segTrafficLoadN, mid, i, segs );
				if ( err != ArchErrNone ) {
					return err;
				}
				emitMemberShape( kArchInvalidId, mid, kArchInvalidId, ShapeSlabPlate, 1u, groupId );
			}
		}
		return ArchErrNone;
	}

	[[nodiscard]] ArchitectureError generateSuspensionBridge( const BridgeSpec& spec ) noexcept {
		uint32_t segs = spec.segmentCount < 4u ? 4u : spec.segmentCount;
		if ( ( segs & 1u ) != 0u ) {
			segs += 1u;
		}
		const float L = spec.spanLengthM;
		const float backstayL = 0.25f * L;
		const float zDeck = spec.deckElevationM;
		const float hTower = spec.riseOrTowerHeightM;
		const float zTop = zDeck + hTower;
		const float dSag = 0.78f * hTower;
		const float segLen = L / static_cast<float>( segs );
		const float segTrafficLoadN = spec.liveTrafficLoadKPa * 1000.0f * spec.deckWidthM * segLen;
		const uint32_t groupId = 200u;

		uint32_t leftAnchor = 0u;
		uint32_t rightAnchor = 0u;
		uint32_t leftBase = 0u;
		uint32_t rightBase = 0u;
		const float laPos[3]{ spec.originM[0] - backstayL, spec.originM[1], spec.originM[2] };
		const float raPos[3]{ spec.originM[0] + L + backstayL, spec.originM[1], spec.originM[2] };
		const float lbPos[3]{ spec.originM[0], spec.originM[1], spec.originM[2] };
		const float rbPos[3]{ spec.originM[0] + L, spec.originM[1], spec.originM[2] };

		if ( auto e = addNode( laPos, true, 0u, 0.0f, kNodeFlagCableAnchorage, leftAnchor );
			 e != ArchErrNone ) {
			return e;
		}
		if ( auto e = addNode( lbPos, true, 0u, 0.0f, kNodeFlagNone, leftBase ); e != ArchErrNone ) {
			return e;
		}
		if ( auto e = addNode( rbPos, true, 0u, 0.0f, kNodeFlagNone, rightBase ); e != ArchErrNone ) {
			return e;
		}
		if ( auto e = addNode( raPos, true, 0u, 0.0f, kNodeFlagCableAnchorage, rightAnchor );
			 e != ArchErrNone ) {
			return e;
		}

		uint32_t deckNodes[36]{};
		uint32_t cableNodes[36]{};
		for ( uint32_t i = 0u; i <= segs; ++i ) {
			const float t = static_cast<float>( i ) / static_cast<float>( segs );
			const float x = spec.originM[0] + t * L;
			const float dPos[3]{ x, spec.originM[1], spec.originM[2] + zDeck };
			if ( auto e = addNode( dPos, false, 1u, 0.0f, kNodeFlagDeckNode, deckNodes[i] );
				 e != ArchErrNone ) {
				return e;
			}
			const float zCable = spec.originM[2] + zTop - 4.0f * dSag * t * ( 1.0f - t );
			const float cPos[3]{ x, spec.originM[1], zCable };
			const uint16_t cFlags = ( i == 0u || i == segs ) ? kNodeFlagTowerTop : kNodeFlagNone;
			if ( auto e = addNode( cPos, false, 2u, 0.0f, cFlags, cableNodes[i] ); e != ArchErrNone ) {
				return e;
			}
		}

		// Two grounded towers (lower shaft + upper tower above deck).
		uint32_t mid = 0u;
		const float towerDim = ( spec.primaryMaterial == ArchMatStructuralSteel ) ? 0.55f : 0.90f;
		if ( auto e =
				 addMember( leftBase, deckNodes[0], RoleColumnPier, spec.primaryMaterial, towerDim, towerDim,
							kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagCompressionPreferred,
							groupId, 0u, 0.0f, mid );
			 e != ArchErrNone ) {
			return e;
		}
		if ( auto e = addMember( deckNodes[0], cableNodes[0], RoleColumnPier, spec.primaryMaterial, towerDim,
								 towerDim,
								 kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagCompressionPreferred,
								 groupId, 1u, 0.0f, mid );
			 e != ArchErrNone ) {
			return e;
		}
		if ( auto e = addMember( rightBase, deckNodes[segs], RoleColumnPier, spec.primaryMaterial, towerDim,
								 towerDim,
								 kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagCompressionPreferred,
								 groupId, 0u, 0.0f, mid );
			 e != ArchErrNone ) {
			return e;
		}
		if ( auto e = addMember( deckNodes[segs], cableNodes[segs], RoleColumnPier, spec.primaryMaterial,
								 towerDim, towerDim,
								 kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagCompressionPreferred,
								 groupId, 1u, 0.0f, mid );
			 e != ArchErrNone ) {
			return e;
		}

		// Main catenary cables + shore anchorage backstays (tension-only!).
		const uint32_t mainCableFlags =
			kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagTensionOnly | kMemberFlagMainCable;
		if ( auto e = addMember( leftAnchor, cableNodes[0], RoleTensionCableTie, spec.cableOrChordMaterial,
								 0.18f, 0.18f, mainCableFlags, groupId, 2u, 0.0f, mid );
			 e != ArchErrNone ) {
			return e;
		}
		if ( auto e = addMember( cableNodes[segs], rightAnchor, RoleTensionCableTie, spec.cableOrChordMaterial,
								 0.18f, 0.18f, mainCableFlags, groupId, 2u, 0.0f, mid );
			 e != ArchErrNone ) {
			return e;
		}
		for ( uint32_t i = 0u; i < segs; ++i ) {
			if ( auto e = addMember( cableNodes[i], cableNodes[i + 1u], RoleTensionCableTie,
									 spec.cableOrChordMaterial, 0.18f, 0.18f, mainCableFlags, groupId, 2u, 0.0f,
									 mid, i, segs );
				 e != ArchErrNone ) {
				return e;
			}
			emitMemberShape( kArchInvalidId, mid, kArchInvalidId, ShapeCableSegment, 1u, groupId );
		}

		// Vertical tension suspender hangers.
		const uint32_t hangerFlags =
			kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagTensionOnly | kMemberFlagHangerCable;
		for ( uint32_t i = 1u; i < segs; ++i ) {
			if ( auto e =
					 addMember( deckNodes[i], cableNodes[i], RoleTensionCableTie, spec.cableOrChordMaterial,
								0.10f, 0.10f, hangerFlags, groupId, 1u, 0.0f, mid, i, segs );
				 e != ArchErrNone ) {
				return e;
			}
			emitMemberShape( kArchInvalidId, mid, kArchInvalidId, ShapeCableSegment, 1u, groupId );
		}

		// Suspended deck girder beams.
		for ( uint32_t i = 0u; i < segs; ++i ) {
			if ( auto e = addMember( deckNodes[i], deckNodes[i + 1u], RoleBeamLintel, spec.cableOrChordMaterial,
									 0.22f, 0.32f, kMemberFlagIntact | kMemberFlagLoadBearing, groupId, 1u,
									 segTrafficLoadN, mid, i, segs );
				 e != ArchErrNone ) {
				return e;
			}
			emitMemberShape( kArchInvalidId, mid, kArchInvalidId, ShapeBeamPrism, 1u, groupId );
		}

		return ArchErrNone;
	}

	[[nodiscard]] ArchitectureError generatePrattTrussBridge( const BridgeSpec& spec ) noexcept {
		uint32_t segs = spec.segmentCount < 4u ? 4u : spec.segmentCount;
		if ( ( segs & 1u ) != 0u ) {
			segs += 1u;
		}
		const float L = spec.spanLengthM;
		const float zDeck = spec.deckElevationM;
		const float hTruss = spec.riseOrTowerHeightM;
		const float segLen = L / static_cast<float>( segs );
		const float segTrafficLoadN = spec.liveTrafficLoadKPa * 1000.0f * spec.deckWidthM * segLen;
		const uint32_t groupId = 300u;

		uint32_t leftBase = 0u;
		uint32_t rightBase = 0u;
		const float lbPos[3]{ spec.originM[0], spec.originM[1], spec.originM[2] };
		const float rbPos[3]{ spec.originM[0] + L, spec.originM[1], spec.originM[2] };
		if ( auto e = addNode( lbPos, true, 0u, 0.0f, kNodeFlagNone, leftBase ); e != ArchErrNone ) {
			return e;
		}
		if ( auto e = addNode( rbPos, true, 0u, 0.0f, kNodeFlagNone, rightBase ); e != ArchErrNone ) {
			return e;
		}

		uint32_t botNodes[36]{};
		uint32_t topNodes[36]{};
		for ( uint32_t i = 0u; i <= segs; ++i ) {
			const float x = spec.originM[0] + static_cast<float>( i ) * segLen;
			const float bPos[3]{ x, spec.originM[1], spec.originM[2] + zDeck };
			if ( auto e = addNode( bPos, false, 1u, 0.0f, kNodeFlagDeckNode, botNodes[i] ); e != ArchErrNone ) {
				return e;
			}
			if ( i > 0u && i < segs ) {
				const float tPos[3]{ x, spec.originM[1], spec.originM[2] + zDeck + hTruss };
				if ( auto e = addNode( tPos, false, 2u, 0.0f, kNodeFlagNone, topNodes[i] ); e != ArchErrNone ) {
					return e;
				}
			}
		}

		uint32_t mid = 0u;
		// Grounded end abutment piers.
		if ( auto e = addMember( leftBase, botNodes[0], RoleColumnPier, spec.primaryMaterial, 0.65f, 0.65f,
								 kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagCompressionPreferred,
								 groupId, 0u, 0.0f, mid );
			 e != ArchErrNone ) {
			return e;
		}
		if ( auto e = addMember( rightBase, botNodes[segs], RoleColumnPier, spec.primaryMaterial, 0.65f, 0.65f,
								 kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagCompressionPreferred,
								 groupId, 0u, 0.0f, mid );
			 e != ArchErrNone ) {
			return e;
		}

		// Bottom tension chord (deck level).
		for ( uint32_t i = 0u; i < segs; ++i ) {
			if ( auto e =
					 addMember( botNodes[i], botNodes[i + 1u], RoleBeamLintel, spec.cableOrChordMaterial, 0.18f,
								0.24f, kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagTrussBottomChord,
								groupId, 1u, segTrafficLoadN, mid, i, segs );
				 e != ArchErrNone ) {
				return e;
			}
			emitMemberShape( kArchInvalidId, mid, kArchInvalidId, ShapeBeamPrism, 1u, groupId );
		}

		// Top compression chord.
		for ( uint32_t i = 1u; i + 1u < segs; ++i ) {
			if ( auto e =
					 addMember( topNodes[i], topNodes[i + 1u], RoleBeamLintel, spec.cableOrChordMaterial, 0.18f,
								0.24f, kMemberFlagIntact | kMemberFlagLoadBearing | kMemberFlagTrussTopChord,
								groupId, 2u, 0.0f, mid, i, segs );
				 e != ArchErrNone ) {
				return e;
			}
			emitMemberShape( kArchInvalidId, mid, kArchInvalidId, ShapeBeamPrism, 1u, groupId );
		}

		// End compression inclined portals + vertical posts + Pratt tension diagonals.
		if ( auto e = addMember( botNodes[0], topNodes[1], RoleTrussDiagonal, spec.cableOrChordMaterial, 0.18f,
								 0.18f, kMemberFlagIntact | kMemberFlagLoadBearing, groupId, 1u, 0.0f, mid, 0u,
								 segs );
			 e != ArchErrNone ) {
			return e;
		}
		if ( auto e = addMember(
				 botNodes[segs], topNodes[segs - 1u], RoleTrussDiagonal, spec.cableOrChordMaterial, 0.18f,
				 0.18f, kMemberFlagIntact | kMemberFlagLoadBearing, groupId, 1u, 0.0f, mid, segs - 1u, segs );
			 e != ArchErrNone ) {
			return e;
		}
		for ( uint32_t i = 1u; i < segs; ++i ) {
			if ( auto e = addMember( botNodes[i], topNodes[i], RoleColumnPier, spec.cableOrChordMaterial, 0.16f,
									 0.16f, kMemberFlagIntact | kMemberFlagLoadBearing, groupId, 1u, 0.0f, mid,
									 i, segs );
				 e != ArchErrNone ) {
				return e;
			}
		}
		const uint32_t half = segs / 2u;
		for ( uint32_t i = 1u; i + 1u < segs; ++i ) {
			const uint32_t u = ( i < half ) ? topNodes[i] : botNodes[i];
			const uint32_t v = ( i < half ) ? botNodes[i + 1u] : topNodes[i + 1u];
			if ( auto e =
					 addMember( u, v, RoleTrussDiagonal, spec.cableOrChordMaterial, 0.14f, 0.14f,
								kMemberFlagIntact | kMemberFlagLoadBearing, groupId, 1u, 0.0f, mid, i, segs );
				 e != ArchErrNone ) {
				return e;
			}
		}
		return ArchErrNone;
	}

	// ========================================================================
	// Internal Zero-Alloc Static Equilibrium & Progressive Collapse Engine
	// ========================================================================
	static constexpr uint8_t kGroupNone = 0u;
	static constexpr uint8_t kGroupArch = 1u;
	static constexpr uint8_t kGroupSuspension = 2u;
	static constexpr uint8_t kGroupTruss = 3u;

	[[nodiscard]] uint32_t findGroupSlot( uint32_t groupId, uint32_t groupCount ) const noexcept {
		for ( uint32_t i = 0u; i < groupCount; ++i ) {
			if ( groupIds_[i] == groupId ) {
				return i;
			}
		}
		return kArchInvalidId;
	}

	void emitCollapseEvent( const StructuralMember& m, CollapseCause cause, uint32_t wave,
							uint32_t islandId ) noexcept {
		if ( collapseEvents_.size() >= config_.capacity.maxCollapseEvents ) {
			return;
		}
		const ArchitectureMaterialProps& mat =
			config_.material( static_cast<ArchitectureMaterialKind>( m.material ) );
		StructuralCollapseEvent ev{};
		ev.structureId = structureId_;
		ev.memberId = m.memberId;
		ev.islandId = islandId;
		ev.cascadeWave = wave;
		for ( int k = 0; k < 3; ++k ) {
			ev.worldPosM[k] = 0.5f * ( m.startM[k] + m.endM[k] );
		}
		ev.halfExtM[0] = std::max( 0.05f, 0.5f * std::fabs( m.endM[0] - m.startM[0] ) + 0.5f * m.widthM );
		ev.halfExtM[1] = std::max( 0.05f, 0.5f * std::fabs( m.endM[1] - m.startM[1] ) + 0.5f * m.widthM );
		ev.halfExtM[2] = std::max( 0.05f, 0.5f * std::fabs( m.endM[2] - m.startM[2] ) + 0.5f * m.depthM );
		ev.massKg = std::max( 1.0f, m.selfMassKg );

		const float dropHeightM = std::max( 0.35f, ev.worldPosM[2] );
		const float gravEnergyJ = ev.massKg * config_.gravityMps2 * dropHeightM;
		const float fractureSurfJ = mat.fractureEnergyJm2 * m.areaM2;
		ev.fractureEnergyJ =
			std::max( 1.0f, fractureSurfJ + gravEnergyJ * config_.collapseEnergyToDebrisRatio );

		const float speedMps =
			std::sqrt( 2.0f * ( gravEnergyJ * config_.collapseEnergyToDebrisRatio ) / ev.massKg );
		const float outDirX = archHashRange( static_cast<uint64_t>( structureId_ ) * 31ull + m.memberId,
											 wave + 1u, -0.35f, 0.35f );
		const float outDirY = archHashRange( static_cast<uint64_t>( structureId_ ) * 31ull + m.memberId,
											 wave + 7u, -0.35f, 0.35f );
		const float vNorm = std::sqrt( outDirX * outDirX + outDirY * outDirY + 1.0f );
		ev.linearVelMps[0] = speedMps * ( outDirX / vNorm );
		ev.linearVelMps[1] = speedMps * ( outDirY / vNorm );
		ev.linearVelMps[2] = -speedMps * ( 1.0f / vNorm );
		for ( int k = 0; k < 3; ++k ) {
			ev.impulseNs[k] = ev.massKg * ev.linearVelMps[k];
		}

		const float leverM =
			std::max( 0.25f, m.cantileverLeverM > 0.0f ? m.cantileverLeverM : 0.5f * m.lengthM );
		const float spinMag = std::min( 8.0f, speedMps / std::max( 0.5f, leverM ) );
		ev.angularVelRadS[0] = spinMag * ( outDirY >= 0.0f ? 1.0f : -1.0f ) * 0.6f;
		ev.angularVelRadS[1] = spinMag * ( outDirX >= 0.0f ? -1.0f : 1.0f ) * 0.6f;
		ev.angularVelRadS[2] = spinMag * 0.15f;

		ev.peakUtilization = detail::finiteOr( m.utilization, 1.0f );
		ev.decayKtAtFailure = detail::finiteOr( m.decayKtFactor, 1.0f );
		ev.role = m.role;
		ev.material = m.material;
		ev.failureMode = m.failureMode;
		ev.cause = static_cast<uint8_t>( cause );
		ev.destructionMaterialSlot = archDestructionMaterialSlot( m.material );
		ev.openingAreaM2 = m.lengthM * std::max( m.widthM, m.depthM );
		ev.groupId = m.groupId;
		ev.storyIndex = m.storyIndex;
		ev.breachNormal[0] = outDirX / vNorm;
		ev.breachNormal[1] = outDirY / vNorm;
		ev.breachNormal[2] = 1.0f / vNorm;
		ev.flags = m.flags;
		collapseEvents_.push_back( ev );
	}

	[[nodiscard]] StructuralSolveSummary runProgressiveCascade( CollapseCause cascadeCause ) noexcept {
		StructuralSolveSummary summary{};
		const uint32_t nNodes = static_cast<uint32_t>( nodes_.size() );
		const uint32_t nMembers = static_cast<uint32_t>( members_.size() );
		if ( nNodes == 0u || nMembers == 0u ) {
			return summary;
		}

		const uint32_t eventsBefore = static_cast<uint32_t>( collapseEvents_.size() );
		uint32_t totalWaves = 0u;
		uint32_t totalIters = 0u;

		const uint32_t maxRedistWaves = std::min( std::max( 1u, config_.maxCascadeDepth ),
												  std::max( 1u, config_.maxRedistributionIterations ) );
		for ( uint32_t wave = 1u; wave <= maxRedistWaves; ++wave ) {
			++totalIters;
			summary = evaluateStaticPass();

			// Detect newly overloaded or unanchored intact members.
			uint32_t newlyFailed = 0u;
			for ( uint32_t e = 0u; e < nMembers; ++e ) {
				memberIsland_[e] = 0u;
			}

			// Assign connected component island IDs to newly detached/unanchored members.
			for ( uint32_t e = 0u; e < nMembers; ++e ) {
				const StructuralMember& m = members_[e];
				if ( ( m.flags & kMemberFlagIntact ) == 0u ) {
					continue;
				}
				const bool unanchored = ( m.flags & kMemberFlagUnanchored ) != 0u;
				const bool overloaded = ( m.flags & kMemberFlagLoadBearing ) != 0u &&
										( m.utilization >= config_.safetyFactorLimit );
				if ( !unanchored && !overloaded ) {
					continue;
				}
				if ( unanchored && memberIsland_[e] == 0u ) {
					const uint16_t islandId = nextIslandId_++;
					// Zero-alloc BFS over unanchored connected members sharing nodes.
					uint32_t qHead = 0u;
					uint32_t qTail = 0u;
					for ( uint32_t i = 0u; i < nNodes; ++i ) {
						nodeVisited_[i] = 0u;
					}
					nodeVisited_[m.nodeA] = 1u;
					bfsQueue_[qTail++] = m.nodeA;
					if ( nodeVisited_[m.nodeB] == 0u ) {
						nodeVisited_[m.nodeB] = 1u;
						bfsQueue_[qTail++] = m.nodeB;
					}
					memberIsland_[e] = islandId;
					while ( qHead < qTail ) {
						const uint32_t u = bfsQueue_[qHead++];
						for ( uint32_t k = 0u; k < nMembers; ++k ) {
							const StructuralMember& mk = members_[k];
							if ( ( mk.flags & kMemberFlagIntact ) == 0u ||
								 ( mk.flags & kMemberFlagUnanchored ) == 0u || memberIsland_[k] != 0u ) {
								continue;
							}
							if ( mk.nodeA == u || mk.nodeB == u ) {
								memberIsland_[k] = islandId;
								const uint32_t nb = ( mk.nodeA == u ) ? mk.nodeB : mk.nodeA;
								if ( nodeVisited_[nb] == 0u ) {
									nodeVisited_[nb] = 1u;
									bfsQueue_[qTail++] = nb;
								}
							}
						}
					}
				}
			}

			for ( uint32_t e = 0u; e < nMembers; ++e ) {
				StructuralMember& m = members_[e];
				if ( ( m.flags & kMemberFlagIntact ) == 0u ) {
					continue;
				}
				const bool unanchored = ( m.flags & kMemberFlagUnanchored ) != 0u;
				const bool overloaded = ( m.flags & kMemberFlagLoadBearing ) != 0u &&
										( m.utilization >= config_.safetyFactorLimit );
				if ( !unanchored && !overloaded ) {
					continue;
				}

				m.flags &= ~kMemberFlagIntact;
				m.flags |= kMemberFlagFailed;
				m.integrity01 = 0.0f;
				m.cascadeWave = static_cast<uint8_t>( std::min<uint32_t>( wave, 255u ) );
				m.islandId = memberIsland_[e] != 0u ? memberIsland_[e] : nextIslandId_++;

				CollapseCause evCause = cascadeCause;
				if ( unanchored ) {
					evCause = CollapseCauseUnanchoredSubIsland;
				} else if ( m.failureMode == FailArchThrustLoss ) {
					evCause = CollapseCauseArchKeystoneLoss;
				} else if ( m.failureMode == FailCantileverOverturn ) {
					evCause = CollapseCauseCantileverBreak;
				} else if ( ( m.flags & kMemberFlagWeakenedByDecay ) != 0u &&
							cascadeCause == CollapseCauseDecayKtWeakening ) {
					evCause = CollapseCauseDecayKtWeakening;
				}
				emitCollapseEvent( m, evCause, wave, m.islandId );
				++newlyFailed;
			}

			if ( newlyFailed == 0u ) {
				break;
			}
			totalWaves = wave;
		}

		// Final settled pass on surviving intact members.
		++totalIters;
		summary = evaluateStaticPass();
		summary.solverIterations = totalIters;
		summary.cascadeWaves = totalWaves;
		summary.collapseEventsEmitted = static_cast<uint32_t>( collapseEvents_.size() ) - eventsBefore;

		// Count total distinct detached islands across failed members.
		uint32_t maxIsland = 0u;
		uint32_t totalFailed = 0u;
		for ( const StructuralMember& m : members_ ) {
			if ( ( m.flags & kMemberFlagFailed ) != 0u ) {
				++totalFailed;
				if ( m.islandId > maxIsland ) {
					maxIsland = m.islandId;
				}
			}
		}
		summary.failedMembers = totalFailed;
		summary.detachedIslandCount = maxIsland;
		summary.inEquilibrium = ( summary.failedMembers == 0u && summary.unanchoredMembers == 0u &&
								  summary.maxLoadBearingUtilization < config_.safetyFactorLimit )
									? 1u
									: 0u;
		return summary;
	}

	[[nodiscard]] StructuralSolveSummary evaluateStaticPass() noexcept {
		StructuralSolveSummary summary{};
		const uint32_t nNodes = static_cast<uint32_t>( nodes_.size() );
		const uint32_t nMembers = static_cast<uint32_t>( members_.size() );
		summary.totalMembers = nMembers;

		// 1. Reset per-pass state.
		for ( uint32_t u = 0u; u < nNodes; ++u ) {
			nodes_[u].reactionVerticalN = 0.0f;
			nodeGroundedReachable_[u] = 0u;
			nodeHasVerticalSupport_[u] = 0u;
			nodeSupportDist_[u] = kArchInvalidId;
			nodeSupportRoot_[u] = ( nodes_[u].flags & kNodeFlagGrounded ) != 0u ? u : kArchInvalidId;
			nodeVerticalLoadN_[u] = std::max( 0.0f, detail::finiteOr( nodes_[u].appliedLoadN, 0.0f ) );
			adjHead_[u] = 0u;
		}
		adjHead_[nNodes] = 0u;

		for ( uint32_t e = 0u; e < nMembers; ++e ) {
			StructuralMember& m = members_[e];
			if ( ( m.flags & kMemberFlagIntact ) == 0u ) {
				continue;
			}
			m.axialForceN = 0.0f;
			m.shearForceN = 0.0f;
			m.bendingMomentNm = 0.0f;
			m.utilization = 0.0f;
			m.archThrustN = 0.0f;
			m.cantileverLeverM = 0.0f;
			m.failureMode = FailNone;
			m.flags &= ~kMemberFlagUnanchored;
			++summary.intactMembers;
			if ( ( m.flags & kMemberFlagLoadBearing ) != 0u ) {
				++summary.loadBearingMembers;
			}
		}

		// 2. Discover structural span groups (arch rings, suspension cables, Pratt trusses) & check closure.
		const uint32_t maxGroups = static_cast<uint32_t>( groupIds_.size() );
		uint32_t groupCount = 0u;
		for ( uint32_t e = 0u; e < nMembers; ++e ) {
			const StructuralMember& m = members_[e];
			uint8_t gk = kGroupNone;
			if ( ( m.flags & kMemberFlagArchRing ) != 0u ) {
				gk = kGroupArch;
			} else if ( ( m.flags & kMemberFlagMainCable ) != 0u ) {
				gk = kGroupSuspension;
			} else if ( ( m.flags & ( kMemberFlagTrussTopChord | kMemberFlagTrussBottomChord ) ) != 0u ) {
				gk = kGroupTruss;
			}
			if ( gk == kGroupNone ) {
				continue;
			}
			uint32_t slot = findGroupSlot( m.groupId, groupCount );
			if ( slot == kArchInvalidId && groupCount < maxGroups ) {
				slot = groupCount++;
				groupIds_[slot] = m.groupId;
				groupKind_[slot] = gk;
				groupClosed_[slot] = 1u;
				groupLoadN_[slot] = 0.0f;
				groupMinX_[slot] = std::numeric_limits<float>::max();
				groupMaxX_[slot] = -std::numeric_limits<float>::max();
				groupMinZ_[slot] = std::numeric_limits<float>::max();
				groupMaxZ_[slot] = -std::numeric_limits<float>::max();
				groupCenterX_[slot] = 0.0f;
				groupCenterY_[slot] = 0.0f;
			}
		}

		for ( uint32_t g = 0u; g < groupCount; ++g ) {
			const uint32_t gid = groupIds_[g];
			const uint8_t gk = groupKind_[g];
			uint32_t totalKeyElems = 0u;
			uint32_t intactKeyElems = 0u;
			uint32_t intactKeystones = 0u;
			uint32_t springingA = kArchInvalidId;
			uint32_t springingB = kArchInvalidId;
			float sumY = 0.0f;
			uint32_t yCount = 0u;

			for ( uint32_t e = 0u; e < nMembers; ++e ) {
				const StructuralMember& m = members_[e];
				if ( m.groupId != gid ) {
					continue;
				}
				const bool intact = ( m.flags & kMemberFlagIntact ) != 0u;
				const bool isGroupCore =
					( gk == kGroupArch && ( m.flags & kMemberFlagArchRing ) != 0u ) ||
					( gk == kGroupSuspension && ( m.flags & kMemberFlagMainCable ) != 0u ) ||
					( gk == kGroupTruss &&
					  ( ( m.flags & ( kMemberFlagTrussTopChord | kMemberFlagTrussBottomChord ) ) != 0u ||
						m.role == RoleTrussDiagonal || m.role == RoleColumnPier ) );
				if ( !isGroupCore ) {
					continue;
				}
				++totalKeyElems;
				if ( intact ) {
					++intactKeyElems;
					if ( ( m.flags & kMemberFlagKeystone ) != 0u ) {
						++intactKeystones;
					}
				}
				const StructuralNode& na = nodes_[m.nodeA];
				const StructuralNode& nb = nodes_[m.nodeB];
				const bool measureElevation =
					( gk != kGroupTruss ) ||
					( ( m.flags & ( kMemberFlagTrussTopChord | kMemberFlagTrussBottomChord ) ) != 0u );
				groupMinX_[g] = std::min( groupMinX_[g], std::min( na.posM[0], nb.posM[0] ) );
				groupMaxX_[g] = std::max( groupMaxX_[g], std::max( na.posM[0], nb.posM[0] ) );
				if ( measureElevation ) {
					groupMinZ_[g] = std::min( groupMinZ_[g], std::min( na.posM[2], nb.posM[2] ) );
					groupMaxZ_[g] = std::max( groupMaxZ_[g], std::max( na.posM[2], nb.posM[2] ) );
				}
				sumY += 0.5f * ( na.posM[1] + nb.posM[1] );
				++yCount;

				auto checkAnchor = [&]( uint32_t nid ) noexcept {
					const uint16_t nf = nodes_[nid].flags;
					const bool isEndSupport = ( ( nf & kNodeFlagGrounded ) != 0u ) ||
											  ( gk == kGroupArch && ( nf & kNodeFlagArchSpringing ) != 0u );
					if ( isEndSupport ) {
						if ( springingA == kArchInvalidId ) {
							springingA = nid;
						} else if ( springingA != nid && springingB == kArchInvalidId ) {
							springingB = nid;
						}
					}
				};
				checkAnchor( m.nodeA );
				checkAnchor( m.nodeB );
			}

			groupSpanM_[g] = std::max( 0.5f, groupMaxX_[g] - groupMinX_[g] );
			groupRiseM_[g] = std::max( 0.5f, groupMaxZ_[g] - groupMinZ_[g] );
			groupCenterX_[g] = 0.5f * ( groupMinX_[g] + groupMaxX_[g] );
			groupCenterY_[g] = yCount > 0u ? ( sumY / static_cast<float>( yCount ) ) : 0.0f;

			if ( gk == kGroupArch ) {
				groupClosed_[g] =
					( totalKeyElems > 0u && intactKeyElems == totalKeyElems && intactKeystones > 0u &&
					  springingA != kArchInvalidId && springingB != kArchInvalidId )
						? 1u
						: 0u;
			} else if ( gk == kGroupSuspension ) {
				// Suspension cable requires intact main cables + grounded anchorages + intact towers.
				uint32_t totalTowers = 0u;
				uint32_t intactTowers = 0u;
				for ( uint32_t e = 0u; e < nMembers; ++e ) {
					const StructuralMember& m = members_[e];
					if ( m.groupId == gid && m.role == RoleColumnPier ) {
						++totalTowers;
						if ( ( m.flags & kMemberFlagIntact ) != 0u ) {
							++intactTowers;
						}
					}
				}
				groupClosed_[g] =
					( totalKeyElems > 0u && intactKeyElems == totalKeyElems && intactTowers == totalTowers &&
					  springingA != kArchInvalidId && springingB != kArchInvalidId )
						? 1u
						: 0u;
			} else if ( gk == kGroupTruss ) {
				groupClosed_[g] = ( totalKeyElems > 0u && intactKeyElems == totalKeyElems &&
									springingA != kArchInvalidId && springingB != kArchInvalidId )
									  ? 1u
									  : 0u;
			}
		}

		// 3. Build CSR adjacency over intact load-bearing members.
		for ( uint32_t e = 0u; e < nMembers; ++e ) {
			const StructuralMember& m = members_[e];
			if ( ( m.flags & kMemberFlagIntact ) == 0u || ( m.flags & kMemberFlagLoadBearing ) == 0u ) {
				continue;
			}
			// Broken suspension main cable cannot conduct support across the snap.
			if ( ( m.flags & ( kMemberFlagMainCable | kMemberFlagHangerCable ) ) != 0u ) {
				const uint32_t slot = findGroupSlot( m.groupId, groupCount );
				if ( slot != kArchInvalidId && groupKind_[slot] == kGroupSuspension &&
					 groupClosed_[slot] == 0u ) {
					continue;
				}
			}
			adjHead_[m.nodeA + 1u] += 1u;
			adjHead_[m.nodeB + 1u] += 1u;
		}
		for ( uint32_t u = 0u; u < nNodes; ++u ) {
			adjHead_[u + 1u] += adjHead_[u];
			adjCursor_[u] = adjHead_[u];
		}
		for ( uint32_t e = 0u; e < nMembers; ++e ) {
			const StructuralMember& m = members_[e];
			if ( ( m.flags & kMemberFlagIntact ) == 0u || ( m.flags & kMemberFlagLoadBearing ) == 0u ) {
				continue;
			}
			if ( ( m.flags & ( kMemberFlagMainCable | kMemberFlagHangerCable ) ) != 0u ) {
				const uint32_t slot = findGroupSlot( m.groupId, groupCount );
				if ( slot != kArchInvalidId && groupKind_[slot] == kGroupSuspension &&
					 groupClosed_[slot] == 0u ) {
					continue;
				}
			}
			const uint32_t pA = adjCursor_[m.nodeA]++;
			adjMember_[pA] = e;
			adjNeighbor_[pA] = m.nodeB;
			const uint32_t pB = adjCursor_[m.nodeB]++;
			adjMember_[pB] = e;
			adjNeighbor_[pB] = m.nodeA;
		}

		// 4. Grounded reachability BFS over all intact load-bearing members.
		{
			uint32_t qHead = 0u;
			uint32_t qTail = 0u;
			for ( uint32_t u = 0u; u < nNodes; ++u ) {
				if ( ( nodes_[u].flags & kNodeFlagGrounded ) != 0u ) {
					nodeGroundedReachable_[u] = 1u;
					nodeSupportDist_[u] = 0u;
					nodeSupportRoot_[u] = u;
					bfsQueue_[qTail++] = u;
				}
			}
			while ( qHead < qTail ) {
				const uint32_t u = bfsQueue_[qHead++];
				const uint32_t dNext = nodeSupportDist_[u] + 1u;
				for ( uint32_t idx = adjHead_[u]; idx < adjHead_[u + 1u]; ++idx ) {
					const uint32_t v = adjNeighbor_[idx];
					if ( nodeGroundedReachable_[v] == 0u ) {
						nodeGroundedReachable_[v] = 1u;
						nodeSupportDist_[v] = dNext;
						nodeSupportRoot_[v] = nodeSupportRoot_[u];
						bfsQueue_[qTail++] = v;
					}
				}
			}
		}

		// 5. Direct vertical/funicular/suspension/truss support-tree BFS (identifies cantilevers cleanly!).
		{
			uint32_t qHead = 0u;
			uint32_t qTail = 0u;
			for ( uint32_t u = 0u; u < nNodes; ++u ) {
				if ( ( nodes_[u].flags & kNodeFlagGrounded ) != 0u ) {
					nodeHasVerticalSupport_[u] = 1u;
					bfsQueue_[qTail++] = u;
				}
			}
			while ( qHead < qTail ) {
				const uint32_t u = bfsQueue_[qHead++];
				const float zu = nodes_[u].posM[2];
				for ( uint32_t idx = adjHead_[u]; idx < adjHead_[u + 1u]; ++idx ) {
					const uint32_t v = adjNeighbor_[idx];
					if ( nodeHasVerticalSupport_[v] != 0u ) {
						continue;
					}
					const StructuralMember& m = members_[adjMember_[idx]];
					const float zv = nodes_[v].posM[2];
					bool supportsV = false;
					if ( m.role == RoleFoundation ) {
						supportsV = true;
					} else if ( m.role == RoleColumnPier || m.role == RoleLoadBearingWall ||
								m.role == RoleRoofTruss ) {
						supportsV = ( zv > zu + 0.05f );
					} else if ( ( m.flags & kMemberFlagArchRing ) != 0u ) {
						const uint32_t slot = findGroupSlot( m.groupId, groupCount );
						supportsV = ( slot != kArchInvalidId && groupClosed_[slot] != 0u );
					} else if ( m.role == RoleTensionCableTie ) {
						const uint32_t slot = findGroupSlot( m.groupId, groupCount );
						if ( slot != kArchInvalidId && groupKind_[slot] == kGroupSuspension ) {
							supportsV = ( groupClosed_[slot] != 0u );
						} else {
							// Standalone tension hanger supporting a lower load from a higher anchor.
							supportsV = ( zv < zu - 0.05f );
						}
					} else if ( m.role == RoleTrussDiagonal ||
								( m.flags & ( kMemberFlagTrussTopChord | kMemberFlagTrussBottomChord ) ) !=
									0u ) {
						const uint32_t slot = findGroupSlot( m.groupId, groupCount );
						supportsV = ( slot != kArchInvalidId && groupClosed_[slot] != 0u );
					}
					if ( supportsV ) {
						nodeHasVerticalSupport_[v] = 1u;
						bfsQueue_[qTail++] = v;
					}
				}
			}
		}

		// 6. Accumulate dead + superimposed gravity loads into nodal tributary loads (exact global
		// conservation).
		float totalGravityN = 0.0f;
		for ( uint32_t u = 0u; u < nNodes; ++u ) {
			if ( nodeGroundedReachable_[u] != 0u ) {
				totalGravityN += nodeVerticalLoadN_[u];
			}
		}

		for ( uint32_t e = 0u; e < nMembers; ++e ) {
			StructuralMember& m = members_[e];
			if ( ( m.flags & kMemberFlagIntact ) == 0u ) {
				continue;
			}
			const bool reachA = nodeGroundedReachable_[m.nodeA] != 0u;
			const bool reachB = nodeGroundedReachable_[m.nodeB] != 0u;
			if ( !reachA && !reachB ) {
				m.flags |= kMemberFlagUnanchored;
				m.failureMode = FailUnanchoredDetachment;
				m.utilization = config_.safetyFactorLimit + 1.0f;
				++summary.unanchoredMembers;
				continue;
			}
			if ( m.role == RoleFoundation ) {
				continue;
			}
			const float wMember = m.selfMassKg * config_.gravityMps2 + m.superimposedLoadN;
			totalGravityN += wMember;
			if ( reachA && reachB ) {
				nodeVerticalLoadN_[m.nodeA] += 0.5f * wMember;
				nodeVerticalLoadN_[m.nodeB] += 0.5f * wMember;
			} else if ( reachA ) {
				nodeVerticalLoadN_[m.nodeA] += wMember;
			} else {
				nodeVerticalLoadN_[m.nodeB] += wMember;
			}
		}

		// 7a. Suspension deck hanger upward transfer (suspended deck nodes hang directly from overhead
		// hangers).
		for ( uint32_t u = 0u; u < nNodes; ++u ) {
			if ( nodeGroundedReachable_[u] == 0u || ( nodes_[u].flags & kNodeFlagGrounded ) != 0u ) {
				continue;
			}
			const float loadU = nodeVerticalLoadN_[u];
			if ( loadU <= 1.0e-6f ) {
				continue;
			}
			const float zu = nodes_[u].posM[2];
			uint32_t hangerCount = 0u;
			for ( uint32_t idx = adjHead_[u]; idx < adjHead_[u + 1u]; ++idx ) {
				const StructuralMember& m = members_[adjMember_[idx]];
				const uint32_t v = adjNeighbor_[idx];
				if ( ( m.flags & kMemberFlagHangerCable ) != 0u && nodes_[v].posM[2] > zu + 0.05f ) {
					++hangerCount;
				}
			}
			if ( hangerCount == 0u ) {
				continue;
			}
			const float share = loadU / static_cast<float>( hangerCount );
			for ( uint32_t idx = adjHead_[u]; idx < adjHead_[u + 1u]; ++idx ) {
				StructuralMember& m = members_[adjMember_[idx]];
				const uint32_t v = adjNeighbor_[idx];
				if ( ( m.flags & kMemberFlagHangerCable ) != 0u && nodes_[v].posM[2] > zu + 0.05f ) {
					const float dzAbs = std::fabs( nodes_[v].posM[2] - zu );
					const float sinTheta = detail::clampF( dzAbs / std::max( 0.05f, m.lengthM ), 0.25f, 1.0f );
					m.axialForceN -= share / sinTheta; // Pure hanger tension!
					nodeVerticalLoadN_[v] += share;
					const uint32_t gSlot = findGroupSlot( m.groupId, groupCount );
					if ( gSlot != kArchInvalidId && groupKind_[gSlot] == kGroupSuspension ) {
						groupLoadN_[gSlot] += share;
					}
				}
			}
			nodeVerticalLoadN_[u] = 0.0f;
		}

		// 7b. Sort nodes for DAG top-down load transfer: non-grounded sorted by (supportDist desc, z desc, id
		// desc).
		for ( uint32_t u = 0u; u < nNodes; ++u ) {
			sortedNodes_[u] = u;
		}
		std::sort( sortedNodes_.begin(), sortedNodes_.begin() + static_cast<std::ptrdiff_t>( nNodes ),
				   [&]( uint32_t a, uint32_t b ) noexcept {
					   const bool gA = ( nodes_[a].flags & kNodeFlagGrounded ) != 0u;
					   const bool gB = ( nodes_[b].flags & kNodeFlagGrounded ) != 0u;
					   if ( gA != gB ) {
						   return !gA; // Non-grounded first, grounded last.
					   }
					   const uint32_t dA = nodeSupportDist_[a];
					   const uint32_t dB = nodeSupportDist_[b];
					   if ( dA != dB ) {
						   return dA > dB;
					   }
					   if ( nodes_[a].posM[2] != nodes_[b].posM[2] ) {
						   return nodes_[a].posM[2] > nodes_[b].posM[2];
					   }
					   return a > b;
				   } );

		// 8. Route vertical gravity loads strictly along decreasing nodeSupportDist_ (guaranteed cycle-free
		// DAG!), bounded by config_.maxRedistributionIterations.
		const uint32_t maxRedistIters = std::max( 1u, config_.maxRedistributionIterations );
		for ( uint32_t redistIter = 0u; redistIter < maxRedistIters; ++redistIter ) {
			bool movedLoad = false;
			for ( uint32_t i = 0u; i < nNodes; ++i ) {
				const uint32_t u = sortedNodes_[i];
				if ( nodeGroundedReachable_[u] == 0u ) {
					continue;
				}
				const float loadU = nodeVerticalLoadN_[u];
				if ( ( nodes_[u].flags & kNodeFlagGrounded ) != 0u ) {
					if ( loadU > 0.0f ) {
						nodes_[u].reactionVerticalN += loadU;
						nodeVerticalLoadN_[u] = 0.0f;
					}
					continue;
				}
				if ( loadU <= 1.0e-6f ) {
					continue;
				}

				const uint32_t distU = nodeSupportDist_[u];
				const float zu = nodes_[u].posM[2];

				// Pass A: Prefer direct downward vertical / closed-arch / intact-cable / tension-hanger support
				// edges.
				float stiffnessSum = 0.0f;
				bool usePriority1 = false;
				for ( int pass = 0; pass < 2; ++pass ) {
					stiffnessSum = 0.0f;
					for ( uint32_t idx = adjHead_[u]; idx < adjHead_[u + 1u]; ++idx ) {
						const uint32_t v = adjNeighbor_[idx];
						if ( nodeSupportDist_[v] >= distU ) {
							continue;
						}
						const StructuralMember& m = members_[adjMember_[idx]];
						const float zv = nodes_[v].posM[2];
						const bool isDirect = ( ( m.role == RoleColumnPier || m.role == RoleLoadBearingWall ||
												  m.role == RoleRoofTruss || m.role == RoleTrussDiagonal ) &&
												zv < zu - 0.05f ) ||
											  ( m.role == RoleTensionCableTie && zv > zu + 0.05f ) ||
											  ( ( m.flags & kMemberFlagMainCable ) != 0u ) ||
											  ( ( m.flags & kMemberFlagArchRing ) != 0u );
						if ( pass == 0 && !isDirect ) {
							continue;
						}
						const ArchitectureMaterialProps& mat =
							config_.material( static_cast<ArchitectureMaterialKind>( m.material ) );
						const float kStiff = std::max(
							1.0f, ( mat.youngsModulusGPa * kArchModulusToPa * m.areaM2 * m.integrity01 ) /
									  std::max( 0.1f, m.lengthM ) );
						stiffnessSum += kStiff;
					}
					if ( stiffnessSum > 0.0f ) {
						usePriority1 = ( pass == 0 );
						break;
					}
				}

				if ( stiffnessSum <= 0.0f ) {
					continue;
				}

				nodeVerticalLoadN_[u] = 0.0f;
				movedLoad = true;
				for ( uint32_t idx = adjHead_[u]; idx < adjHead_[u + 1u]; ++idx ) {
					const uint32_t v = adjNeighbor_[idx];
					if ( nodeSupportDist_[v] >= distU ) {
						continue;
					}
					StructuralMember& m = members_[adjMember_[idx]];
					const float zv = nodes_[v].posM[2];
					const bool isDirect = ( ( m.role == RoleColumnPier || m.role == RoleLoadBearingWall ||
											  m.role == RoleRoofTruss || m.role == RoleTrussDiagonal ) &&
											zv < zu - 0.05f ) ||
										  ( m.role == RoleTensionCableTie && zv > zu + 0.05f ) ||
										  ( ( m.flags & kMemberFlagMainCable ) != 0u ) ||
										  ( ( m.flags & kMemberFlagArchRing ) != 0u );
					if ( usePriority1 && !isDirect ) {
						continue;
					}

					const ArchitectureMaterialProps& mat =
						config_.material( static_cast<ArchitectureMaterialKind>( m.material ) );
					const float kStiff =
						std::max( 1.0f, ( mat.youngsModulusGPa * kArchModulusToPa * m.areaM2 * m.integrity01 ) /
											std::max( 0.1f, m.lengthM ) );
					const float share = loadU * ( kStiff / stiffnessSum );
					nodeVerticalLoadN_[v] += share;

					// Record group load for arches, suspension spans, and trusses.
					const uint32_t gSlot = findGroupSlot( m.groupId, groupCount );
					if ( gSlot != kArchInvalidId ) {
						if ( groupKind_[gSlot] == kGroupArch && ( m.flags & kMemberFlagArchRing ) != 0u ) {
							groupLoadN_[gSlot] += share;
						} else if ( groupKind_[gSlot] == kGroupSuspension &&
									( m.flags & kMemberFlagHangerCable ) != 0u ) {
							groupLoadN_[gSlot] += share;
						} else if ( groupKind_[gSlot] == kGroupTruss &&
									( m.flags & kMemberFlagTrussBottomChord ) != 0u ) {
							groupLoadN_[gSlot] += share;
						}
					}

					// Accumulate internal force on the member.
					const float dzAbs = std::fabs( zv - zu );
					const float sinTheta = detail::clampF( dzAbs / std::max( 0.05f, m.lengthM ), 0.25f, 1.0f );
					const float cosTheta = std::sqrt( std::max( 0.0f, 1.0f - sinTheta * sinTheta ) );

					if ( m.role == RoleTensionCableTie ) {
						if ( ( m.flags & kMemberFlagMainCable ) == 0u ) {
							// Direct tension hanger / tie rod (negative axialForceN = tension!).
							m.axialForceN -= share / sinTheta;
						}
					} else if ( ( m.role == RoleColumnPier || m.role == RoleLoadBearingWall ||
								  m.role == RoleRoofTruss ) &&
								zv < zu - 0.05f ) {
						// Compression column / wall / pitched rafter.
						m.axialForceN += share / sinTheta;
						if ( m.role == RoleRoofTruss ) {
							m.shearForceN += share * cosTheta;
							m.bendingMomentNm += 0.125f * share * cosTheta * m.lengthM;
						}
					} else if ( m.role == RoleBeamLintel || m.role == RoleFloorSlab ) {
						// Horizontal load redistribution across beam/slab (cantilever if u lost vertical
						// support!).
						m.shearForceN += share;
						if ( nodeHasVerticalSupport_[u] == 0u ) {
							m.bendingMomentNm += share * m.lengthM;
							m.cantileverLeverM = std::max( m.cantileverLeverM, m.lengthM );
						} else {
							m.bendingMomentNm += 0.125f * share * m.lengthM;
						}
					}
				}
			}
			bool hasResidualLoad = false;
			for ( uint32_t u = 0u; u < nNodes; ++u ) {
				if ( nodeGroundedReachable_[u] != 0u && nodeVerticalLoadN_[u] > 1.0e-6f ) {
					hasResidualLoad = true;
					break;
				}
			}
			if ( !movedLoad || !hasResidualLoad ) {
				break;
			}
		}

		// 9. Apply closed/broken arch thrust, suspension main cable catenary tension, Pratt truss & beam
		// bending. Also compute total deck+arch load for broken arch spans cleanly.
		for ( uint32_t g = 0u; g < groupCount; ++g ) {
			if ( groupKind_[g] == kGroupArch ) {
				float archSelfAndDeckLoad = 0.0f;
				for ( uint32_t e = 0u; e < nMembers; ++e ) {
					const StructuralMember& m = members_[e];
					if ( m.groupId == groupIds_[g] && ( m.flags & kMemberFlagIntact ) != 0u ) {
						archSelfAndDeckLoad += m.selfMassKg * config_.gravityMps2 + m.superimposedLoadN;
					}
				}
				groupLoadN_[g] = std::max( groupLoadN_[g], archSelfAndDeckLoad );
			} else if ( groupKind_[g] == kGroupSuspension ) {
				float deckLoad = 0.0f;
				for ( uint32_t e = 0u; e < nMembers; ++e ) {
					const StructuralMember& m = members_[e];
					if ( m.groupId == groupIds_[g] && ( m.flags & kMemberFlagIntact ) != 0u &&
						 ( m.role == RoleBeamLintel || ( m.flags & kMemberFlagHangerCable ) != 0u ) ) {
						deckLoad += m.selfMassKg * config_.gravityMps2 + m.superimposedLoadN;
					}
				}
				groupLoadN_[g] = std::max( groupLoadN_[g], deckLoad );
			} else if ( groupKind_[g] == kGroupTruss ) {
				float trussLoad = 0.0f;
				for ( uint32_t e = 0u; e < nMembers; ++e ) {
					const StructuralMember& m = members_[e];
					if ( m.groupId == groupIds_[g] && ( m.flags & kMemberFlagIntact ) != 0u &&
						 m.role != RoleColumnPier ) {
						trussLoad += m.selfMassKg * config_.gravityMps2 + m.superimposedLoadN;
					}
				}
				groupLoadN_[g] = std::max( groupLoadN_[g], trussLoad );
			}
		}

		for ( uint32_t e = 0u; e < nMembers; ++e ) {
			StructuralMember& m = members_[e];
			if ( ( m.flags & kMemberFlagIntact ) == 0u || ( m.flags & kMemberFlagUnanchored ) != 0u ||
				 ( m.flags & kMemberFlagLoadBearing ) == 0u ) {
				continue;
			}
			const float wMember = m.selfMassKg * config_.gravityMps2 + m.superimposedLoadN;
			const uint32_t gSlot = findGroupSlot( m.groupId, groupCount );

			if ( ( m.flags & kMemberFlagArchRing ) != 0u && gSlot != kArchInvalidId ) {
				const float wArch = groupLoadN_[gSlot];
				const float spanM = groupSpanM_[gSlot];
				const float riseM = groupRiseM_[gSlot];
				const float midX = 0.5f * ( m.startM[0] + m.endM[0] );
				const float dxFromCrown = std::fabs( midX - groupCenterX_[gSlot] );
				if ( groupClosed_[gSlot] != 0u ) {
					// Closed funicular masonry arch: parabolic compressive thrust line!
					const float thrustH = ( wArch * spanM ) / ( 8.0f * riseM );
					const float localV = wArch * ( dxFromCrown / std::max( 0.5f, spanM ) );
					m.archThrustN = thrustH;
					m.axialForceN = std::sqrt( thrustH * thrustH + localV * localV );
					const float residualRatio = 1.0f - config_.archThrustTransferRatio;
					m.bendingMomentNm = residualRatio * ( wMember * m.lengthM / 12.0f );
					m.shearForceN = residualRatio * 0.5f * wMember;
				} else {
					// Arch ring broken (keystone or voussoir lost): horizontal thrust drops to 0,
					// remaining half-arch cantilevers from springing abutment in bending tension!
					const float halfLoad = 0.5f * wArch;
					const float leverM = std::max( 0.25f * spanM, 0.5f * spanM - dxFromCrown );
					m.archThrustN = 0.0f;
					m.axialForceN = 0.0f;
					m.cantileverLeverM = std::max( m.cantileverLeverM, leverM );
					m.bendingMomentNm = std::max( m.bendingMomentNm, halfLoad * leverM );
					m.shearForceN = std::max( m.shearForceN, halfLoad );
				}
			} else if ( ( m.flags & kMemberFlagMainCable ) != 0u && gSlot != kArchInvalidId ) {
				if ( groupClosed_[gSlot] != 0u ) {
					const float wSpan = groupLoadN_[gSlot];
					const float spanM = groupSpanM_[gSlot] * 0.667f; // Main span excluding shore backstays.
					const float sagM = std::max( 0.5f, groupRiseM_[gSlot] * 0.55f );
					const float thrustH = ( wSpan * spanM ) / ( 8.0f * sagM );
					const float dx = std::fabs( m.endM[0] - m.startM[0] );
					const float dz = std::fabs( m.endM[2] - m.startM[2] );
					const float tanTheta = dz / std::max( 0.2f, dx );
					m.axialForceN = -thrustH * std::sqrt( 1.0f + tanTheta * tanTheta ); // Pure tension!
				}
			} else if ( m.role == RoleColumnPier && gSlot != kArchInvalidId &&
						groupKind_[gSlot] == kGroupSuspension && groupClosed_[gSlot] != 0u ) {
				// Suspension bridge towers carry half the suspended deck vertical reaction plus backstay
				// downward pull.
				m.axialForceN = std::max( m.axialForceN, 0.65f * groupLoadN_[gSlot] + wMember );
			} else if ( gSlot != kArchInvalidId && groupKind_[gSlot] == kGroupTruss &&
						( ( m.flags & ( kMemberFlagTrussTopChord | kMemberFlagTrussBottomChord ) ) != 0u ||
						  m.role == RoleTrussDiagonal ) ) {
				const float wTruss = groupLoadN_[gSlot];
				const float spanM = groupSpanM_[gSlot];
				const float depthM = std::max( 0.5f, groupRiseM_[gSlot] );
				const float midX = 0.5f * ( m.startM[0] + m.endM[0] ) - groupMinX_[gSlot];
				const float x = detail::clampF( midX, 0.0f, spanM );
				const float wPerM = wTruss / std::max( 1.0f, spanM );
				const float mX = 0.5f * wPerM * x * ( spanM - x );
				const float vX = std::fabs( wPerM * ( 0.5f * spanM - x ) );
				if ( groupClosed_[gSlot] != 0u ) {
					if ( ( m.flags & kMemberFlagTrussTopChord ) != 0u ) {
						m.axialForceN = mX / depthM; // Compression
					} else if ( ( m.flags & kMemberFlagTrussBottomChord ) != 0u ) {
						m.axialForceN = -( mX / depthM ); // Tension
						m.bendingMomentNm += wMember * m.lengthM / 8.0f;
						m.shearForceN += 0.5f * wMember;
					} else if ( m.role == RoleTrussDiagonal ) {
						const float dz = std::fabs( m.endM[2] - m.startM[2] );
						const float sinT = detail::clampF( dz / std::max( 0.1f, m.lengthM ), 0.25f, 1.0f );
						const bool isEndPortal =
							( m.spanPanelIndex == 0u || m.spanPanelIndex + 1u == m.spanPanelCount );
						m.axialForceN = isEndPortal ? ( vX / sinT ) : -( vX / sinT );
					}
				} else {
					m.cantileverLeverM = std::max( m.cantileverLeverM, 0.5f * spanM );
					m.bendingMomentNm = std::max( m.bendingMomentNm, 0.5f * wTruss * 0.5f * spanM );
					m.shearForceN = std::max( m.shearForceN, 0.5f * wTruss );
				}
			} else if ( m.role == RoleBeamLintel || m.role == RoleFloorSlab ) {
				const bool supA = nodeHasVerticalSupport_[m.nodeA] != 0u;
				const bool supB = nodeHasVerticalSupport_[m.nodeB] != 0u;
				if ( supA && supB ) {
					const float divisor = ( m.role == RoleFloorSlab ) ? 16.0f : 8.0f;
					m.shearForceN += 0.5f * wMember;
					m.bendingMomentNm += ( wMember * m.lengthM ) / divisor;
				} else if ( supA || supB ) {
					m.shearForceN += wMember;
					m.bendingMomentNm += 0.5f * wMember * m.lengthM;
					m.cantileverLeverM = std::max( m.cantileverLeverM, m.lengthM );
				}
			}
		}

		// 10. Evaluate per-member utilization via shared CPU/GPU stress kernel & summarize equilibrium.
		float totalReactionsN = 0.0f;
		for ( uint32_t u = 0u; u < nNodes; ++u ) {
			if ( ( nodes_[u].flags & kNodeFlagGrounded ) != 0u ) {
				totalReactionsN += detail::finiteOr( nodes_[u].reactionVerticalN, 0.0f );
			}
		}

		for ( uint32_t e = 0u; e < nMembers; ++e ) {
			StructuralMember& m = members_[e];
			if ( ( m.flags & kMemberFlagIntact ) == 0u ) {
				continue;
			}
			if ( ( m.flags & kMemberFlagUnanchored ) != 0u ) {
				if ( m.utilization > summary.maxUtilization ) {
					summary.maxUtilization = m.utilization;
					summary.worstMemberId = m.memberId;
				}
				if ( ( m.flags & kMemberFlagLoadBearing ) != 0u ) {
					summary.maxLoadBearingUtilization =
						std::max( summary.maxLoadBearingUtilization, m.utilization );
				}
				continue;
			}
			if ( ( m.flags & kMemberFlagLoadBearing ) == 0u ) {
				m.utilization = 0.0f;
				m.failureMode = FailNone;
				continue;
			}
			const ArchitectureMaterialProps& mat =
				config_.material( static_cast<ArchitectureMaterialKind>( m.material ) );
			const float kEff = ( m.cantileverLeverM > 0.0f ) ? 2.0f : 1.0f;
			uint8_t mode = FailNone;
			const float u = detail::finiteOr( evaluateMemberUtilizationPod( m, mat, kEff, mode ), 0.0f );
			m.utilization = u;
			m.effectiveCapacityScale =
				detail::clampF( m.integrity01 / std::max( 1.0f, m.decayKtFactor ), 0.0f, 1.0f );

			if ( u >= config_.safetyFactorLimit ) {
				const uint32_t gSlot = findGroupSlot( m.groupId, groupCount );
				if ( ( m.flags & kMemberFlagArchRing ) != 0u && gSlot != kArchInvalidId &&
					 groupClosed_[gSlot] == 0u ) {
					m.failureMode = FailArchThrustLoss;
				} else if ( m.cantileverLeverM > 0.0f && mode == FailFlexuralBending ) {
					m.failureMode = FailCantileverOverturn;
				} else {
					m.failureMode = mode != FailNone ? mode : FailFlexuralBending;
				}
			} else {
				m.failureMode = FailNone;
			}

			if ( u > summary.maxUtilization ) {
				summary.maxUtilization = u;
				summary.worstMemberId = m.memberId;
			}
			if ( u > summary.maxLoadBearingUtilization ) {
				summary.maxLoadBearingUtilization = u;
			}
		}

		summary.totalGravityLoadN = totalGravityN;
		summary.totalFoundationReactionN = totalReactionsN;
		summary.equilibriumResidualRatio =
			std::fabs( totalReactionsN - totalGravityN ) / std::max( 1.0f, totalGravityN );
		return summary;
	}

	LoadBearingArchitectureConfig config_{};
	uint32_t structureId_ = 0u;
	uint16_t nextIslandId_ = 1u;
	StructuralSolveSummary lastSummary_{};

	std::vector<StructuralNode> nodes_{};
	std::vector<StructuralMember> members_{};
	std::vector<ArchitecturalRoom> rooms_{};
	std::vector<ArchitecturalPortal> portals_{};
	std::vector<ArchitecturalShapeCell> shapes_{};
	std::vector<StreetNetworkNode> streetNodes_{};
	std::vector<StreetNetworkSegment> streetSegments_{};
	std::vector<CityBlockLot> cityLots_{};
	std::vector<StructuralCollapseEvent> collapseEvents_{};

	// Pre-allocated solver scratch storage (strictly 0 heap allocations during steady-state solves!).
	std::vector<uint32_t> adjHead_{};
	std::vector<uint32_t> adjMember_{};
	std::vector<uint32_t> adjNeighbor_{};
	std::vector<uint32_t> adjCursor_{};
	std::vector<uint8_t> nodeGroundedReachable_{};
	std::vector<uint8_t> nodeHasVerticalSupport_{};
	std::vector<uint32_t> nodeSupportDist_{};
	std::vector<uint32_t> nodeSupportRoot_{};
	std::vector<float> nodeVerticalLoadN_{};
	std::vector<uint8_t> nodeVisited_{};
	std::vector<uint32_t> bfsQueue_{};
	std::vector<uint32_t> sortedNodes_{};
	std::vector<uint16_t> memberIsland_{};

	std::vector<uint32_t> groupIds_{};
	std::vector<uint8_t> groupClosed_{};
	std::vector<uint8_t> groupKind_{};
	std::vector<float> groupLoadN_{};
	std::vector<float> groupSpanM_{};
	std::vector<float> groupRiseM_{};
	std::vector<float> groupCenterX_{};
	std::vector<float> groupCenterY_{};
	std::vector<float> groupMinX_{};
	std::vector<float> groupMaxX_{};
	std::vector<float> groupMinZ_{};
	std::vector<float> groupMaxZ_{};

	std::vector<uint8_t> roomVisited_{};
	std::vector<uint32_t> roomQueue_{};
	std::vector<uint8_t> streetVisited_{};
	std::vector<uint32_t> streetQueue_{};
};

} // namespace engine::world::architecture
