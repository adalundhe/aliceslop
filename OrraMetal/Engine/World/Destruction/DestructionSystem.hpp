#pragma once

#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/SystemScheduler.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::world::destruction {

using engine::core::V2;
using engine::core::V3;
using engine::core::V4;

// ============================================================================
// Physics-Coupled Anisotropic Destructive Environment System
//
// Research grounding & physical calibration:
//   - Brittle masonry & glass: Griffith critical energy release rate G_c,
//     stress intensity K_Ic, Mohr-Coulomb friction clamping on mortar bed
//     joints, and Weibull weakest-link flaw dispersion w = (-ln u)^(1/m).
//   - Timber orthotropy: USDA Wood Handbook ch. 5 — lengthwise splitting
//     perpendicular to grain (G_c ~ 320 J/m^2, sigma_t ~ 3.2 MPa) vs tough
//     cross-grain fiber fracture (G_c ~ 4200 J/m^2, sigma_t ~ 48 MPa).
//   - Cast/wrought iron: Von Mises ductile plastic yielding & hinge bending
//     accumulating plasticStrain / plasticBendRad before ultimate ductile tear.
//   - Cantilever collapse: reverse-topological support-tree gravity moment
//     check M_g = M_sub * g * d_horiz vs bond section modulus S = b*h^2/6,
//     accounting for twin-pier arch compression redundancy.
//   - Conservation: zero-work impacts break 0 bonds; rigid chunk velocities
//     v_i = v_cm + omega x r_i use double-precision 3x3 parallel-axis inertia
//     and respect post-fracture energy balance at DestructionStyle::realismDefault().
//   - Execution: 0 Hz event-driven Domain::FractureDeformation (0 CPU when idle,
//     exact causal wakeup on CombatImpactEvent / RigidContactEvent), zero per-tick
//     heap allocations!
// ============================================================================

inline constexpr uint32_t kMaxStructuralCells = 128;
inline constexpr uint32_t kMaxStructuralBonds = 384;
inline constexpr uint32_t kMaxStructuralAdj = kMaxStructuralBonds * 2;
inline constexpr uint32_t kMaxDetachedIslands = kMaxStructuralCells;
inline constexpr uint32_t kMaxDustEventsPerImpact = 64;
inline constexpr uint32_t kMaxStructuresInWorld = 64;
inline constexpr uint32_t kMaxWavefrontHops = 5;

enum class StructuralMaterialKind : uint8_t {
	MasonryStone = 0,	 // Ashlar limestone + lime mortar seams (Griffith / Mohr-Coulomb / Weibull)
	Timber = 1,			 // Orthotropic oak/ash (grain splitting + fibrous splinters)
	CastWroughtIron = 2, // Ductile plastic hinge bend/yield before fatigue tear
	LeadedGlass = 3,	 // High-speed radial + concentric spiderweb shatter
	PlasterCeramic = 4,	 // Layered spalling + high-density fine dust plume
	Count = 5,
};

enum class DestructionError : uint8_t {
	InvalidImpact = 0,
	NonFiniteInput = 1,
	NegativeEnergy = 2,
	InvalidNormal = 3,
	InvalidStyle = 4,
	StructureNotFound = 5,
	CapacityExceeded = 6,
	EventFault = 7,
};

struct StructuralMaterialProps {
	float densityKgM3 = 2410.f;
	float youngsModulusGPa = 24.f;
	float fractureToughnessKicMPaSqrtM = 0.75f;
	float griffithGcJm2 = 180.f;		   // Splitting / primary seam G_c
	float griffithCrossGrainGcJm2 = 180.f; // Cross-grain G_c (Timber ~13x higher)
	float tensileStrengthMPa = 0.42f;	   // Perpendicular / mortar tensile strength
	float tensileParallelMPa = 0.42f;	   // Parallel-to-grain tensile strength (Timber)
	float compressiveStrengthMPa = 28.f;
	float shearStrengthMPa = 0.95f;
	float mohrCoulombFriction = 0.68f;	// Compression strengthens masonry shear!
	float weibullModulus = 6.5f;		// Flaw dispersion m (lower = wider natural scatter)
	float yieldStrengthMPa = 0.42f;		// Ductile onset (Iron ~210 MPa)
	float fracturePlasticStrain = 0.0f; // >0 enables plastic bend before tear
	float waveSpeedMps = 3150.f;
	float hopAttenuation = 0.58f;	   // Per-hop stress wave transmission retention
	float spallDustRatio = 0.015f;	   // Fraction of fracture work -> dust/splinters
	uint16_t physicsMaterialSlot = 11; // Maps to Physics::Material (Limestone=11, Glass=12, Iron=13, Wood=14)
	bool emitsSplinters = false;
};

inline constexpr StructuralMaterialProps materialProps( StructuralMaterialKind k ) noexcept {
	constexpr std::array<StructuralMaterialProps, static_cast<size_t>( StructuralMaterialKind::Count )> kProps =
		{ {
			// MasonryStone: Ashlar limestone (2410 kg/m^3) with historic NHL 3.5 lime mortar bed seams.
			{ 2410.f, 24.f, 0.75f, 180.f, 180.f, 0.42f, 0.42f, 28.0f, 0.95f, 0.68f, 6.5f, 0.42f, 0.00f, 3150.f,
			  0.58f, 0.016f, 11, false },
			// Timber: Orthotropic structural oak/ash (670 kg/m^3): weak lengthwise split vs tough cross-grain.
			{ 670.f, 12.f, 0.42f, 320.f, 4200.f, 3.20f, 48.0f, 36.0f, 8.20f, 0.25f, 9.5f, 3.20f, 0.035f, 4200.f,
			  0.66f, 0.012f, 14, true },
			// CastWroughtIron: Ductile architectural iron (7860 kg/m^3): yields & bends plastically before
			// tear.
			{ 7860.f, 195.f, 42.f, 3800.f, 3800.f, 210.f, 210.f, 520.f, 135.f, 0.05f, 28.f, 155.f, 0.14f,
			  5100.f, 0.78f, 0.004f, 13, false },
			// LeadedGlass: Soda-lime architectural leaded glass in soldered lead cames (2510 kg/m^3).
			{ 2510.f, 70.f, 0.75f, 120.f, 120.f, 12.0f, 12.0f, 350.f, 9.5f, 0.05f, 5.0f, 12.f, 0.00f, 5200.f,
			  0.84f, 0.028f, 12, true },
			// PlasterCeramic: Lime plaster / terracotta ceramic (2050 kg/m^3): fragile spalling + dust plume.
			{ 2050.f, 10.f, 0.28f, 45.f, 45.f, 0.85f, 0.85f, 12.0f, 0.70f, 0.35f, 6.0f, 0.85f, 0.00f, 2200.f,
			  0.45f, 0.048f, 6, false },
		} };
	const auto idx = static_cast<size_t>( k );
	return idx < kProps.size() ? kProps[idx] : kProps[0];
}

// ============================================================================
// Register-Resident Fixed Bitsets (Zero-Pointer BFS & O(1) Graph Mutations)
// ============================================================================
struct Bitset128 {
	uint64_t w[2]{ 0u, 0u };

	constexpr void reset() noexcept {
		w[0] = 0u;
		w[1] = 0u;
	}
	constexpr void set( uint32_t i ) noexcept { w[i >> 6] |= ( uint64_t( 1 ) << ( i & 63u ) ); }
	constexpr void clear( uint32_t i ) noexcept { w[i >> 6] &= ~( uint64_t( 1 ) << ( i & 63u ) ); }
	constexpr bool test( uint32_t i ) const noexcept { return ( ( w[i >> 6] >> ( i & 63u ) ) & 1u ) != 0u; }
	constexpr bool any() const noexcept { return ( w[0] | w[1] ) != 0u; }
	constexpr uint32_t popcount() const noexcept {
		return uint32_t( std::popcount( w[0] ) + std::popcount( w[1] ) );
	}
	constexpr Bitset128 operator&( const Bitset128& o ) const noexcept {
		return { { w[0] & o.w[0], w[1] & o.w[1] } };
	}
	constexpr Bitset128 operator|( const Bitset128& o ) const noexcept {
		return { { w[0] | o.w[0], w[1] | o.w[1] } };
	}
	constexpr Bitset128 operator~() const noexcept { return { { ~w[0], ~w[1] } }; }
	constexpr Bitset128& operator|=( const Bitset128& o ) noexcept {
		w[0] |= o.w[0];
		w[1] |= o.w[1];
		return *this;
	}
	constexpr Bitset128& operator&=( const Bitset128& o ) noexcept {
		w[0] &= o.w[0];
		w[1] &= o.w[1];
		return *this;
	}
	constexpr uint32_t popLsb() noexcept {
		if ( w[0] ) {
			const uint32_t idx = uint32_t( std::countr_zero( w[0] ) );
			w[0] &= w[0] - 1u;
			return idx;
		}
		const uint32_t idx = uint32_t( std::countr_zero( w[1] ) );
		w[1] &= w[1] - 1u;
		return idx + 64u;
	}
};

struct Bitset384 {
	uint64_t w[6]{ 0u, 0u, 0u, 0u, 0u, 0u };

	constexpr void reset() noexcept {
		for ( int k = 0; k < 6; ++k )
			w[k] = 0u;
	}
	constexpr void set( uint32_t i ) noexcept { w[i >> 6] |= ( uint64_t( 1 ) << ( i & 63u ) ); }
	constexpr void clear( uint32_t i ) noexcept { w[i >> 6] &= ~( uint64_t( 1 ) << ( i & 63u ) ); }
	constexpr bool test( uint32_t i ) const noexcept { return ( ( w[i >> 6] >> ( i & 63u ) ) & 1u ) != 0u; }
	constexpr bool any() const noexcept { return ( w[0] | w[1] | w[2] | w[3] | w[4] | w[5] ) != 0u; }
	constexpr bool anyOverlap( const Bitset384& o ) const noexcept {
		return ( ( w[0] & o.w[0] ) | ( w[1] & o.w[1] ) | ( w[2] & o.w[2] ) | ( w[3] & o.w[3] ) |
				 ( w[4] & o.w[4] ) | ( w[5] & o.w[5] ) ) != 0u;
	}
	constexpr uint32_t popLsb() noexcept {
		for ( uint32_t k = 0; k < 6u; ++k ) {
			if ( w[k] ) {
				const uint32_t idx = uint32_t( std::countr_zero( w[k] ) );
				w[k] &= w[k] - 1u;
				return ( k << 6 ) + idx;
			}
		}
		return 0u;
	}
	constexpr uint32_t popcount() const noexcept {
		return uint32_t( std::popcount( w[0] ) + std::popcount( w[1] ) + std::popcount( w[2] ) +
						 std::popcount( w[3] ) + std::popcount( w[4] ) + std::popcount( w[5] ) );
	}
};

// Pure register-resident Bitset128 BFS (touches 0 bonds[] and 0 cells[]!).
inline Bitset128 bitsetBfs( Bitset128 seeds, Bitset128 allowed, const Bitset128* liveAdj ) noexcept {
	Bitset128 visited = seeds & allowed;
	Bitset128 frontier = visited;
	while ( frontier.any() ) {
		const uint32_t u = frontier.popLsb();
		const Bitset128 next = liveAdj[u] & allowed & ( ~visited );
		visited |= next;
		frontier |= next;
	}
	return visited;
}

// ============================================================================
// Artist-Controlled Destruction Style & Multi-LOD Debris Budget
// ============================================================================
struct DestructionStyle {
	float debrisVelocityScale = 1.0f;  // 1.0 = exact conserved momentum; >1 = theatrical blast launch
	float cascadeDramaScale = 1.0f;	   // 1.0 = pure Griffith/cantilever physics; >1 = dramatic chain collapse
	float dustPlumeScale = 1.0f;	   // 1.0 = physical spall fraction; >1 = billowing dust contrast
	float angularSpinScale = 1.0f;	   // 1.0 = exact I^-1 L tumble; >1 = expressive tumbling
	float hangTimeGravityScale = 1.0f; // 1.0 = exact 9.81 m/s^2; <1 = heroic brief slow-arc hang-time

	static constexpr DestructionStyle realismDefault() noexcept { return {}; }
	static constexpr DestructionStyle cinematicAction() noexcept {
		return { 1.35f, 1.25f, 1.85f, 1.35f, 0.90f };
	}
	static constexpr DestructionStyle stylizedAnime() noexcept { return { 2.10f, 1.60f, 3.00f, 1.90f, 0.72f }; }

	bool valid() const noexcept {
#if defined( __aarch64__ )
		const float32x4_t v0 = vld1q_f32( &debrisVelocityScale );
		const uint32x4_t ok0 = vandq_u32( vcgeq_f32( v0, float32x4_t{ 0.f, 0.1f, 0.f, 0.f } ),
										  vcleq_f32( v0, float32x4_t{ 10.f, 6.f, 12.f, 10.f } ) );
		return vminvq_u32( ok0 ) == 0xFFFFFFFFu && hangTimeGravityScale >= 0.1f && hangTimeGravityScale <= 4.f;
#else
		auto ok = []( float v, float lo, float hi ) noexcept {
			return std::isfinite( v ) && v >= lo && v <= hi;
		};
		return ok( debrisVelocityScale, 0.f, 10.f ) && ok( cascadeDramaScale, 0.1f, 6.f ) &&
			   ok( dustPlumeScale, 0.f, 12.f ) && ok( angularSpinScale, 0.f, 10.f ) &&
			   ok( hangTimeGravityScale, 0.1f, 4.f );
#endif
	}
};

struct DebrisLodBudget {
	uint16_t maxActiveRigidIslands = 32;
	uint16_t maxDustEventsPerImpact = 8;
	float lod0DistanceM = 15.f;
	float lod1DistanceM = 40.f;
	float lod2DistanceM = 90.f;
	V3 observerPosCm{};

	uint8_t selectLod( V3 posCm, uint8_t prevLod = 0xFFu, float hysteresisFraction = 0.08f ) const noexcept {
		const float distSqCm = simd_length_squared( posCm - observerPosCm );
		const float hyst = std::clamp( hysteresisFraction, 0.f, 0.25f );
		const float l0BaseCm = lod0DistanceM * 100.f;
		const float l1BaseCm = lod1DistanceM * 100.f;
		const float l2BaseCm = lod2DistanceM * 100.f;

		float l0Cm = l0BaseCm;
		float l1Cm = l1BaseCm;
		float l2Cm = l2BaseCm;
		if ( prevLod <= 3u && hyst > 0.f ) {
			const float h0 = std::min( l0BaseCm * hyst, 0.25f * std::max( 0.f, l1BaseCm - l0BaseCm ) );
			const float h1 = std::min( l1BaseCm * hyst, 0.25f * std::max( 0.f, l2BaseCm - l1BaseCm ) );
			const float h2 = l2BaseCm * hyst;
			// Schmitt hysteresis: promoting inward uses nominal inner threshold;
			// demoting outward requires exceeding (R + h) to prevent LOD boundary chatter!
			if ( prevLod == 0u )
				l0Cm = std::min( l0BaseCm + h0, l1BaseCm );
			if ( prevLod <= 1u )
				l1Cm = std::min( l1BaseCm + h1, l2BaseCm );
			if ( prevLod <= 2u )
				l2Cm = l2BaseCm + h2;
		}
		if ( distSqCm <= l0Cm * l0Cm )
			return 0;
		if ( distSqCm <= l1Cm * l1Cm )
			return 1;
		if ( distSqCm <= l2Cm * l2Cm )
			return 2;
		return 3;
	}
};

struct DestructionSystemConfig {
	DestructionStyle style = DestructionStyle::realismDefault();
	DebrisLodBudget debrisBudget{};

	[[nodiscard]] static engine::core::ConfigResult<DestructionSystemConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		DestructionSystemConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		r.requireObject( "style", [&]( engine::core::ConfigReader& s ) {
			cfg.style.debrisVelocityScale = s.requireFloat( "debris_velocity_scale", 0.f, 10.f );
			cfg.style.cascadeDramaScale = s.requireFloat( "cascade_drama_scale", 0.1f, 6.f );
			cfg.style.dustPlumeScale = s.requireFloat( "dust_plume_scale", 0.f, 12.f );
			cfg.style.angularSpinScale = s.requireFloat( "angular_spin_scale", 0.f, 10.f );
			cfg.style.hangTimeGravityScale = s.requireFloat( "hang_time_gravity_scale", 0.1f, 4.f );
		} );
		r.requireObject( "debris_budget", [&]( engine::core::ConfigReader& b ) {
			cfg.debrisBudget.maxActiveRigidIslands =
				static_cast<uint16_t>( b.requireUint( "max_active_rigid_islands", 1u, 1024u ) );
			cfg.debrisBudget.maxDustEventsPerImpact =
				static_cast<uint16_t>( b.requireUint( "max_dust_events_per_impact", 0u, 256u ) );
			cfg.debrisBudget.lod0DistanceM = b.requireFloat( "lod0_distance_m", 1.f, 500.f );
			cfg.debrisBudget.lod1DistanceM = b.requireFloat( "lod1_distance_m", 1.f, 1000.f );
			cfg.debrisBudget.lod2DistanceM = b.requireFloat( "lod2_distance_m", 1.f, 5000.f );
		} );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<DestructionSystemConfig>( std::move( status ).error() );
		return engine::core::configOk<DestructionSystemConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const DestructionSystemConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<DestructionSystemConfig>( "World/Destruction/DestructionSystem" );
	}
};

// ============================================================================
// Typed Cross-System Destruction Events (EventBus, Trivially Copyable)
// ============================================================================
struct StructureBreachedEvent {
	static constexpr size_t kRingCapacity = 128;
	uint32_t structureId = 0;
	float breachCenterCm[3]{};
	float breachNormal[3]{};
	float openingAreaM2 = 0.f;
	float shelterLossDelta = 0.f;	  // [0..1] opens rain/weather occlusion!
	float gasVentilationDelta = 0.f;  // [0..1] opens GasAtmosphere wind/smoke permeability!
	float navPermeabilityDelta = 0.f; // [0..1] opens AI HTN flanking/breach passage!
	uint16_t brokenBondCount = 0;
	uint16_t detachedCellCount = 0;
};
static_assert( std::is_trivially_copyable_v<StructureBreachedEvent> );

struct DebrisDetachedEvent {
	static constexpr size_t kRingCapacity = 256;
	uint32_t structureId = 0;
	uint32_t islandId = 0;
	float worldPosCm[3]{};
	float halfExtCm[3]{};
	float linearVelMps[3]{};
	float angularVelRadS[3]{};
	float massKg = 0.f;
	float inertiaDiagKgM2[3]{};
	float hangTimeGravityScale = 1.f;
	uint8_t materialKind = 0; // StructuralMaterialKind
	uint8_t lodTier = 0;
	uint16_t cellCount = 0;
};
static_assert( std::is_trivially_copyable_v<DebrisDetachedEvent> );

struct DestructionDustEvent {
	static constexpr size_t kRingCapacity = 256;
	uint32_t structureId = 0;
	float worldPosCm[3]{};
	float normal[3]{};
	float fractureWorkJ = 0.f;
	float plumeRadiusCm = 0.f;
	float dustMassKg = 0.f;
	float velocityMps = 0.f;
	uint8_t materialKind = 0; // StructuralMaterialKind
	uint8_t isSplinter = 0;
	uint16_t particleBudgetHint = 0;
};
static_assert( std::is_trivially_copyable_v<DestructionDustEvent> );

// ============================================================================
// Cache-Line-Aligned Structural Graph Nodes & Bonds (Exact 64 Bytes Each!)
// ============================================================================
namespace cell_flags {
inline constexpr uint8_t kAnchored = 1u << 0;
inline constexpr uint8_t kIntact = 1u << 1;
inline constexpr uint8_t kSpalled = 1u << 2;
inline constexpr uint8_t kLoadBearing = 1u << 3;
} // namespace cell_flags

namespace bond_flags {
inline constexpr uint8_t kIntact = 1u << 0;
inline constexpr uint8_t kRadialGlass = 1u << 1;
inline constexpr uint8_t kConcentricGlass = 1u << 2;
inline constexpr uint8_t kYielded = 1u << 3;
} // namespace bond_flags

struct alignas( 64 ) StructuralCell {
	float localPosCm[3]{};
	float halfExtCm[3]{};
	float grainAxis[3]{ 0.f, 0.f, 1.f };
	float massKg = 0.f;
	float fatigue = 0.f;
	float plasticBendRad = 0.f;
	uint32_t firstAdj = 0;
	uint16_t adjCount = 0;
	uint16_t islandId = 0;
	uint16_t shelterOcclusionBits = 0;
	StructuralMaterialKind material = StructuralMaterialKind::MasonryStone;
	uint8_t flags = cell_flags::kIntact;
	uint32_t weibullSeed = 0;

	bool anchored() const noexcept { return ( flags & cell_flags::kAnchored ) != 0; }
	bool intact() const noexcept { return ( flags & cell_flags::kIntact ) != 0; }
	V3 posCm() const noexcept { return V3{ localPosCm[0], localPosCm[1], localPosCm[2] }; }
	V3 halfCm() const noexcept { return V3{ halfExtCm[0], halfExtCm[1], halfExtCm[2] }; }
	V3 grain() const noexcept { return V3{ grainAxis[0], grainAxis[1], grainAxis[2] }; }
};
static_assert( sizeof( StructuralCell ) == 64 && alignof( StructuralCell ) == 64 );

struct alignas( 64 ) StructuralBond {
	float centroidCm[3]{};			 // 12 B
	float areaM2 = 0.f;				 // 4 B
	float invPulseArea = 0.f;		 // 4 B: 1 / (pulseSec * max(1e-5, areaM2))
	float invPulseSecMod = 0.f;		 // 4 B: 1 / (pulseSec * max(1e-7, sectionModulusM3))
	float invSectionModulusM3 = 0.f; // 4 B: 1 / max(1e-7, sectionModulusM3)
	float fractureWorkJ = 0.f;		 // 4 B: Griffith G_c * A (orthotropy + Weibull flaw)
	float strengthScale = 1.f;		 // 4 B: Weibull flaw multiplier (-ln u)^(1/m)
	float baseTensilePa = 0.f;		 // 4 B: orthotropic base tensile * 1e6 * strengthScale
	float baseCompPa = 0.f;			 // 4 B: compressive * 1e6 * strengthScale
	float baseShearPa = 0.f;		 // 4 B: shear * 1e6 * strengthScale
	float damage = 0.f;				 // 4 B: accumulated fatigue [0..1]
	float plasticStrain = 0.f;		 // 4 B: accumulated ductile yield strain (Iron / Timber)
	float normalCompressionPa = 0.f; // 4 B: static gravity clamping compression (Mohr-Coulomb)
	uint8_t cellA = 0;				 // 1 B (kMaxStructuralCells == 128)
	uint8_t cellB = 0;				 // 1 B
	uint8_t flags = bond_flags::kIntact | ( 4u << 4 ); // bits 0..3 flags, bits 4..6 axis normal code (4=+Z)
	StructuralMaterialKind interfaceMat = StructuralMaterialKind::MasonryStone; // 1 B

	bool intact() const noexcept { return ( flags & bond_flags::kIntact ) != 0; }
	bool yielded() const noexcept { return ( flags & bond_flags::kYielded ) != 0; }
	uint8_t normalCode() const noexcept { return uint8_t( ( flags >> 4 ) & 7u ); }
	V3 posCm() const noexcept { return V3{ centroidCm[0], centroidCm[1], centroidCm[2] }; }
	V3 normalVec() const noexcept {
		constexpr std::array<V3, 6> kAxisNormals = {
			V3{ 1.f, 0.f, 0.f },  V3{ -1.f, 0.f, 0.f }, V3{ 0.f, 1.f, 0.f },
			V3{ 0.f, -1.f, 0.f }, V3{ 0.f, 0.f, 1.f },	V3{ 0.f, 0.f, -1.f },
		};
		const uint32_t c = normalCode();
		return c < 6u ? kAxisNormals[c] : V3{ 0.f, 0.f, 1.f };
	}
};
static_assert( sizeof( StructuralBond ) == 64 && alignof( StructuralBond ) == 64 );

struct AdjEntry {
	uint16_t bondIndex = 0;
	uint16_t neighborCell = 0;
};

// Precomputed 64-byte topology-invariant hot bond record: eliminates divisions,
// sqrts, material branches, and materialProps() lookups in wavefront and cantilever loops!
struct alignas( 64 ) BondHot {
	float centroidCm[3]{};			 // 12 B
	float areaM2 = 0.f;				 // 4 B
	float fractureWorkJ = 0.f;		 // 4 B
	float invAxialTensile = 0.f;	 // 4 B: invPulseArea / max(1e3, baseTensilePa)
	float invAxialComp = 0.f;		 // 4 B: invPulseArea / max(1e3, baseCompPa)
	float shearDenomBase = 0.f;		 // 4 B: max(1e3, baseClampedShearPa) / invPulseArea
	float invShearDenomBaseSq = 0.f; // 4 B: (invPulseArea / max(1e3, baseClampedShearPa))^2
	float invBendTensileSq = 0.f;	 // 4 B: (invPulseSecMod / max(1e3, baseTensilePa))^2
	float frictionScale = 0.f;		 // 4 B: mohrCoulombFriction * strengthScale
	float cantBendCoeffSq = 0.f;	 // 4 B: (g * invSectionModulus / baseCapTensile)^2
	float cantShearCoeffSq = 0.f;	 // 4 B: (g * invArea / baseCapShear)^2
	float boostScaleSq = 1.f;		 // 4 B: LeadedGlass spiderweb boost^2 (1.0 otherwise)
	float cutShearMultSq = 1.f;		 // 4 B: Cut modality shear multiplier^2
	uint8_t cellA = 0;				 // 1 B
	uint8_t cellB = 0;				 // 1 B
	uint8_t flags = 0;				 // 1 B: bits 0..3 flags, bits 4..6 axis normal code
	StructuralMaterialKind interfaceMat = StructuralMaterialKind::MasonryStone; // 1 B

	uint8_t normalCode() const noexcept { return uint8_t( ( flags >> 4 ) & 7u ); }
	V3 posCm() const noexcept { return V3{ centroidCm[0], centroidCm[1], centroidCm[2] }; }
};
static_assert( sizeof( BondHot ) == 64 && alignof( BondHot ) == 64 );

// Compact AoSoA-4 cell AABB block (96 B = 4 cells per NEON load, 16-byte aligned).
struct alignas( 32 ) CellAabbQuad4 {
	float minX[4]{};
	float maxX[4]{};
	float minY[4]{};
	float maxY[4]{};
	float minZ[4]{};
	float maxZ[4]{};
};
static_assert( sizeof( CellAabbQuad4 ) == 96 && alignof( CellAabbQuad4 ) == 32 );

// Compact 32-byte cantilever cell record (4 cells per 128 B cache line on Apple Silicon).
struct alignas( 32 ) CellCantPrecomp {
	float massKg = 0.f;
	float massXCm = 0.f;
	float massYCm = 0.f;
	float posXCm = 0.f;
	float posYCm = 0.f;
	uint32_t firstAdj = 0u;
	uint16_t adjCount = 0u;
	uint16_t pad_ = 0u;
};
static_assert( sizeof( CellCantPrecomp ) == 32 );

// Precomputed double-precision origin-shifted cell inertia & moments for single-pass
// Steiner parallel-axis rigid-body island construction (ONLY read on detached cells!).
struct alignas( 64 ) CellMomentPrecomp {
	double mass = 0.0;
	double mxCm = 0.0;
	double myCm = 0.0;
	double mzCm = 0.0;
	double i00Orig = 0.0;
	double i11Orig = 0.0;
	double i22Orig = 0.0;
	double i01Orig = 0.0;
	double i02Orig = 0.0;
	double i12Orig = 0.0;
	double selfI00 = 0.0;
	double selfI11 = 0.0;
	double selfI22 = 0.0;
	double invSelfI00 = 0.0;
	double invSelfI11 = 0.0;
	double invSelfI22 = 0.0;
};
static_assert( sizeof( CellMomentPrecomp ) == 128 );

// ============================================================================
// Deterministic Weibull Flaw Sampling & Double-Precision 3x3 Inertia Solver
// ============================================================================
namespace detail {

inline float weibullStrengthMultiplier( uint32_t seed, uint32_t bondIndex, float modulusM ) noexcept {
	uint32_t x = seed ^ ( bondIndex * 0x9e3779b9u + 0x85ebca6bu );
	x ^= x >> 16;
	x *= 0x7feb352du;
	x ^= x >> 15;
	x *= 0x846ca68bu;
	x ^= x >> 16;
	// Map to (0.04, 0.96) to avoid extreme singularities while preserving true Weibull scatter.
	const float u = 0.04f + 0.92f * ( float( x & 0x00FFFFFFu ) / float( 0x01000000u ) );
	const float m = std::max( 1.5f, modulusM );
	const float w = std::pow( -std::log( u ), 1.f / m );
	return std::clamp( w, 0.55f, 1.55f );
}

// Analytical double-precision 3x3 symmetric inertia solve I * omega = L.
inline V3 solveInertia3x3( const double I[3][3], V3 angularImpulse ) noexcept {
	const double a = I[0][0], b = I[0][1], c = I[0][2];
	const double d = I[1][1], e = I[1][2], f = I[2][2];
	const double c00 = d * f - e * e;
	const double c01 = c * e - b * f;
	const double c02 = b * e - c * d;
	const double c11 = a * f - c * c;
	const double c12 = b * c - a * e;
	const double c22 = a * d - b * b;
	const double det = a * c00 + b * c01 + c * c02;
	if ( !( std::fabs( det ) > 1.e-12 && std::isfinite( det ) ) ) {
		const double ix = a > 1.e-6 ? double( angularImpulse.x ) / a : 0.0;
		const double iy = d > 1.e-6 ? double( angularImpulse.y ) / d : 0.0;
		const double iz = f > 1.e-6 ? double( angularImpulse.z ) / f : 0.0;
		return V3{ float( ix ), float( iy ), float( iz ) };
	}
	const double invDet = 1.0 / det;
	const double lx = angularImpulse.x, ly = angularImpulse.y, lz = angularImpulse.z;
	return V3{ float( ( c00 * lx + c01 * ly + c02 * lz ) * invDet ),
			   float( ( c01 * lx + c11 * ly + c12 * lz ) * invDet ),
			   float( ( c02 * lx + c12 * ly + c22 * lz ) * invDet ) };
}

inline V3 rotateYawZ( V3 v, float cosYaw, float sinYaw ) noexcept {
	return V3{ v.x * cosYaw - v.y * sinYaw, v.x * sinYaw + v.y * cosYaw, v.z };
}

inline V3 unrotateYawZ( V3 v, float cosYaw, float sinYaw ) noexcept {
	return V3{ v.x * cosYaw + v.y * sinYaw, -v.x * sinYaw + v.y * cosYaw, v.z };
}

} // namespace detail

// ============================================================================
// Impact Input & Fracture/Collapse Result
// ============================================================================
struct StructuralImpact {
	V3 worldPosCm{};
	V3 normal{ 1.f, 0.f, 0.f }; // Unit normal pointing into the struck surface or along wave
	V3 impulseNs{};
	float energyJ = 0.f;
	float blastRadiusCm = 120.f; // Used when modality == Shockwave
	combat::HitModality modality = combat::HitModality::Blunt;
};

struct DetachedCellKinematics {
	uint16_t cellIndex = 0;
	uint16_t islandId = 0;
	V3 worldPosCm{};
	V3 linearVelMps{}; // Exact v_cm + omega x r_i
	V3 angularVelRadS{};
	float massKg = 0.f;
};
static_assert( std::is_trivially_copyable_v<DetachedCellKinematics> );

// Zero-default-init POD array storage so FractureResult construction & copies touch ONLY active entries!
template <class T, size_t N> struct CompactPodArray {
	static_assert( std::is_trivially_copyable_v<T> && std::is_trivially_destructible_v<T> );
	alignas( alignof( T ) ) std::byte storage_[sizeof( T ) * N];

	T* data() noexcept { return std::launder( reinterpret_cast<T*>( storage_ ) ); }
	const T* data() const noexcept { return std::launder( reinterpret_cast<const T*>( storage_ ) ); }
	T& operator[]( size_t i ) noexcept { return data()[i]; }
	const T& operator[]( size_t i ) const noexcept { return data()[i]; }
	void writeAt( size_t i, const T& val ) noexcept {
		std::memcpy( storage_ + i * sizeof( T ), &val, sizeof( T ) );
	}
	T* begin() noexcept { return data(); }
	const T* begin() const noexcept { return data(); }
	T* end() noexcept { return data() + N; }
	const T* end() const noexcept { return data() + N; }
	static constexpr size_t size() noexcept { return N; }
};

struct FractureSummary {
	uint32_t structureId = 0;
	uint16_t brokenBonds = 0;
	uint16_t yieldedBonds = 0;
	uint16_t fatiguedBonds = 0;
	uint16_t cantileverCollapseBonds = 0;
	uint16_t detachedCells = 0;
	uint16_t detachedIslandCount = 0;
	uint16_t dustEventCount = 0;
	uint16_t droppedIslandCount = 0;
	uint16_t droppedDustEventCount = 0;
	float inputEnergyJ = 0.f;
	float fractureWorkJ = 0.f;
	float plasticWorkJ = 0.f;
	float dustWorkJ = 0.f;
	float debrisKineticJ = 0.f;
	bool breached = false;
	StructureBreachedEvent breachEvent{};
};
static_assert( std::is_trivially_copyable_v<FractureSummary> );

struct FractureResult {
	uint32_t structureId = 0;
	uint16_t brokenBonds = 0;
	uint16_t yieldedBonds = 0;
	uint16_t fatiguedBonds = 0;
	uint16_t cantileverCollapseBonds = 0;
	uint16_t detachedCells = 0;
	uint16_t detachedIslandCount = 0;
	uint16_t dustEventCount = 0;
	uint16_t droppedIslandCount = 0;
	uint16_t droppedDustEventCount = 0;

	float inputEnergyJ = 0.f;
	float fractureWorkJ = 0.f;
	float plasticWorkJ = 0.f;
	float dustWorkJ = 0.f;
	float debrisKineticJ = 0.f;

	bool breached = false;
	StructureBreachedEvent breachEvent{};
	CompactPodArray<DebrisDetachedEvent, kMaxDetachedIslands> detachedIslands;
	CompactPodArray<DestructionDustEvent, kMaxDustEventsPerImpact> dustEvents;
	CompactPodArray<DetachedCellKinematics, kMaxStructuralCells> detachedCellMotion;

	FractureResult() noexcept = default;
	FractureResult( const FractureResult& o ) noexcept { copyActiveFrom( o ); }
	FractureResult( FractureResult&& o ) noexcept { copyActiveFrom( o ); }
	FractureResult& operator=( const FractureResult& o ) noexcept {
		if ( this != &o )
			copyActiveFrom( o );
		return *this;
	}
	FractureResult& operator=( FractureResult&& o ) noexcept {
		if ( this != &o )
			copyActiveFrom( o );
		return *this;
	}
	~FractureResult() = default;

	// Copies ONLY the ~112 B header + active populated entries (0 wasted KiB on unused tail slots!).
	void copyActiveFrom( const FractureResult& o ) noexcept {
		structureId = o.structureId;
		brokenBonds = o.brokenBonds;
		yieldedBonds = o.yieldedBonds;
		fatiguedBonds = o.fatiguedBonds;
		cantileverCollapseBonds = o.cantileverCollapseBonds;
		detachedCells = o.detachedCells;
		detachedIslandCount = o.detachedIslandCount;
		dustEventCount = o.dustEventCount;
		droppedIslandCount = o.droppedIslandCount;
		droppedDustEventCount = o.droppedDustEventCount;
		inputEnergyJ = o.inputEnergyJ;
		fractureWorkJ = o.fractureWorkJ;
		plasticWorkJ = o.plasticWorkJ;
		dustWorkJ = o.dustWorkJ;
		debrisKineticJ = o.debrisKineticJ;
		breached = o.breached;
		breachEvent = o.breachEvent;
		const uint32_t nIsl = std::min<uint32_t>( detachedIslandCount, kMaxDetachedIslands );
		if ( nIsl > 0u )
			std::memcpy( detachedIslands.storage_, o.detachedIslands.storage_,
						 size_t( nIsl ) * sizeof( DebrisDetachedEvent ) );
		const uint32_t nDust = std::min<uint32_t>( dustEventCount, kMaxDustEventsPerImpact );
		if ( nDust > 0u )
			std::memcpy( dustEvents.storage_, o.dustEvents.storage_,
						 size_t( nDust ) * sizeof( DestructionDustEvent ) );
		const uint32_t nCells = std::min<uint32_t>( detachedCells, kMaxStructuralCells );
		if ( nCells > 0u )
			std::memcpy( detachedCellMotion.storage_, o.detachedCellMotion.storage_,
						 size_t( nCells ) * sizeof( DetachedCellKinematics ) );
	}

	[[nodiscard]] FractureSummary summary() const noexcept {
		return FractureSummary{
			structureId,
			brokenBonds,
			yieldedBonds,
			fatiguedBonds,
			cantileverCollapseBonds,
			detachedCells,
			detachedIslandCount,
			dustEventCount,
			droppedIslandCount,
			droppedDustEventCount,
			inputEnergyJ,
			fractureWorkJ,
			plasticWorkJ,
			dustWorkJ,
			debrisKineticJ,
			breached,
			breachEvent,
		};
	}

	// Resets ONLY the compact ~112 B header (zeroing 0 unused tail slots!).
	void resetHeader( uint32_t sid, float inEnergyJ ) noexcept {
		structureId = sid;
		brokenBonds = 0;
		yieldedBonds = 0;
		fatiguedBonds = 0;
		cantileverCollapseBonds = 0;
		detachedCells = 0;
		detachedIslandCount = 0;
		dustEventCount = 0;
		droppedIslandCount = 0;
		droppedDustEventCount = 0;
		inputEnergyJ = inEnergyJ;
		fractureWorkJ = 0.f;
		plasticWorkJ = 0.f;
		dustWorkJ = 0.f;
		debrisKineticJ = 0.f;
		breached = false;
		breachEvent = {};
	}
};

namespace detail {

// ============================================================================
// Unified Wave 1 + Wave 2 Solver Core (Shared by DestructibleStructure & Split
// Decima StructuralTopologyResource / StructuralInstanceState for Exact Parity)
// ============================================================================
inline constexpr float kHopAttenuationLut[5] = { 0.58f, 0.66f, 0.78f, 0.84f, 0.45f };

template <class Adapter>
inline Bitset128 solveCantileverCore( Adapter& ad, float dramaScale, uint16_t& outBrokenBonds,
									  uint16_t& outYieldedBonds, uint16_t& outCantileverBonds,
									  float& brokenAreaM2, V3& breachWeightedCenterCm,
									  float& breachWeightSum ) noexcept {
	constexpr uint32_t kMaxCascadePasses = 8;
	const uint32_t nCells = ad.cellCount();
	Bitset128 lastSupported{};
	if ( nCells == 0u )
		return lastSupported;

	uint16_t order[kMaxStructuralCells];
	uint16_t parentBond[kMaxStructuralCells];
	uint16_t parentCell[kMaxStructuralCells];
	uint16_t anchorRoot[kMaxStructuralCells];
	float subMass[kMaxStructuralCells];
	float subMx[kMaxStructuralCells];
	float subMy[kMaxStructuralCells];
	float extMinX[kMaxStructuralCells];
	float extMaxX[kMaxStructuralCells];
	float extMinY[kMaxStructuralCells];
	float extMaxY[kMaxStructuralCells];

	const float dramaScaleSq = dramaScale * dramaScale;
	const Bitset128* const liveAdj = ad.liveAdj();
	bool brokeOnFinalPass = false;

	for ( uint32_t pass = 0; pass < kMaxCascadePasses; ++pass ) {
		const Bitset128 intactC = ad.intactCells();
		const Bitset128 activeAnchors = ad.anchoredMask() & intactC;
		const bool multiAnchor = activeAnchors.popcount() > 1u;

		// Zero pre-pass array initializations: initialize ONLY visited nodes on enqueue,
		// and track opposing anchors lazily via a single 16-byte register Bitset128!
		Bitset128 visited{};
		Bitset128 hasExtAnchorMask{};
		bool anyExtAnchor = false;
		uint32_t head = 0, tail = 0;

		for ( Bitset128 a = activeAnchors; a.any(); ) {
			const uint32_t i = a.popLsb();
			visited.set( i );
			parentBond[i] = 0xFFFFu;
			parentCell[i] = 0xFFFFu;
			anchorRoot[i] = uint16_t( i );
			const auto& ci = ad.cellCant( i );
			subMass[i] = ci.massKg;
			subMx[i] = ci.massXCm;
			subMy[i] = ci.massYCm;
			order[tail++] = uint16_t( i );
		}
		const uint32_t anchorCount = tail;

		auto recordExternalAnchor = [&]( uint16_t node, uint16_t otherAnchorCell ) noexcept {
			const auto& oc = ad.cellCant( otherAnchorCell );
			const float ax = oc.posXCm;
			const float ay = oc.posYCm;
			anyExtAnchor = true;
			if ( !hasExtAnchorMask.test( node ) ) {
				hasExtAnchorMask.set( node );
				extMinX[node] = ax;
				extMaxX[node] = ax;
				extMinY[node] = ay;
				extMaxY[node] = ay;
			} else {
				extMinX[node] = std::min( extMinX[node], ax );
				extMaxX[node] = std::max( extMaxX[node], ax );
				extMinY[node] = std::min( extMinY[node], ay );
				extMaxY[node] = std::max( extMaxY[node], ay );
			}
		};

		// Single-pass BFS with bitset pruning & inline lazy cross-anchor discovery
		while ( head < tail ) {
			const uint16_t u = order[head++];
			const Bitset128 liveU =
				multiAnchor ? ( liveAdj[u] & intactC ) : ( liveAdj[u] & intactC & ( ~visited ) );
			if ( !liveU.any() )
				continue;
			const auto& cu = ad.cellCant( u );
			const uint32_t end = cu.firstAdj + cu.adjCount;
			const uint16_t rootU = anchorRoot[u];
			for ( uint32_t ai = cu.firstAdj; ai < end; ++ai ) {
				const auto& ae = ad.adjEntry( ai );
				const uint16_t v = ae.neighborCell;
				if ( !liveU.test( v ) )
					continue;
				if ( !visited.test( v ) ) {
					visited.set( v );
					parentBond[v] = ae.bondIndex;
					parentCell[v] = u;
					anchorRoot[v] = rootU;
					const auto& cv = ad.cellCant( v );
					subMass[v] = cv.massKg;
					subMx[v] = cv.massXCm;
					subMy[v] = cv.massYCm;
					order[tail++] = v;
				} else if ( anchorRoot[v] != rootU ) {
					recordExternalAnchor( u, anchorRoot[v] );
					recordExternalAnchor( v, rootU );
				}
			}
		}

		lastSupported = visited;
		if ( tail <= anchorCount )
			break;

		// Reverse-topological subtree mass & opposing-anchor envelope accumulation (0 cell[] loads!)
		if ( anyExtAnchor ) {
			for ( uint32_t k = tail; k-- > anchorCount; ) {
				const uint16_t u = order[k];
				const uint16_t p = parentCell[u];
				subMass[p] += subMass[u];
				subMx[p] += subMx[u];
				subMy[p] += subMy[u];
				if ( hasExtAnchorMask.test( u ) ) {
					if ( !hasExtAnchorMask.test( p ) ) {
						hasExtAnchorMask.set( p );
						extMinX[p] = extMinX[u];
						extMaxX[p] = extMaxX[u];
						extMinY[p] = extMinY[u];
						extMaxY[p] = extMaxY[u];
					} else {
						extMinX[p] = std::min( extMinX[p], extMinX[u] );
						extMaxX[p] = std::max( extMaxX[p], extMaxX[u] );
						extMinY[p] = std::min( extMinY[p], extMinY[u] );
						extMaxY[p] = std::max( extMaxY[p], extMaxY[u] );
					}
				}
			}
		} else {
			for ( uint32_t k = tail; k-- > anchorCount; ) {
				const uint16_t u = order[k];
				const uint16_t p = parentCell[u];
				subMass[p] += subMass[u];
				subMx[p] += subMx[u];
				subMy[p] += subMy[u];
			}
		}

		// Zero-division, zero-sqrt gravitational cantilever check via precomputed BondHot coefficients!
		const bool hasDamaged = ad.hasAnyDamagedBonds();
		uint32_t failedThisPass = 0;
		for ( uint32_t k = anchorCount; k < tail; ++k ) {
			const uint16_t u = order[k];
			const uint16_t bIdx = parentBond[u];

			const float mSub = subMass[u];
			if ( mSub <= 1.e-4f )
				continue;
			const auto& bh = ad.bondHot( bIdx );
			const float mdxCm = subMx[u] - mSub * bh.centroidCm[0];
			const float mdyCm = subMy[u] - mSub * bh.centroidCm[1];
			const float mxArmM = mdxCm * 0.01f;
			const float myArmM = mdyCm * 0.01f;
			const float mLeverSqM = mxArmM * mxArmM + myArmM * myArmM;
			const float mSubSq = mSub * mSub;

			// Exact equivalent of horizLeverSqM < 0.12^2 with zero division & zero sqrt!
			if ( mLeverSqM < 0.0144f * mSubSq )
				continue;

			float reliefScaleSq = dramaScaleSq;
			if ( anyExtAnchor && hasExtAnchorMask.test( u ) ) {
				const float projX = std::max( mdxCm * ( extMinX[u] - bh.centroidCm[0] ),
											  mdxCm * ( extMaxX[u] - bh.centroidCm[0] ) );
				const float projY = std::max( mdyCm * ( extMinY[u] - bh.centroidCm[1] ),
											  mdyCm * ( extMaxY[u] - bh.centroidCm[1] ) );
				if ( mSub * ( projX + projY ) > 0.25f * ( mdxCm * mdxCm + mdyCm * mdyCm ) )
					reliefScaleSq = ( 0.18f * 0.18f ) * dramaScaleSq;
			}

			const float bDmg = hasDamaged ? ad.bondDamageVal( bIdx ) : 0.f;
			const float fatigueFactor = ( bDmg == 0.f ) ? 1.f : std::max( 0.15f, 1.f - 0.68f * bDmg );
			const float lhs = ( mLeverSqM * bh.cantBendCoeffSq + mSubSq * bh.cantShearCoeffSq ) * reliefScaleSq;

			if ( lhs >= fatigueFactor * fatigueFactor ) {
				if ( bh.interfaceMat == StructuralMaterialKind::CastWroughtIron ) {
					const float fracStrain = materialProps( bh.interfaceMat ).fracturePlasticStrain;
					const float curPs = ad.bondPlasticVal( bIdx );
					if ( curPs < fracStrain ) {
						const float nextPs = std::min( fracStrain, curPs + 0.08f );
						ad.setBondPlastic( bIdx, nextPs );
						ad.markBondYielded( bIdx );
						ad.addCellPlasticBend( u, 0.12f );
						++outYieldedBonds;
						if ( nextPs < fracStrain )
							continue;
					}
				}
				ad.breakBond( bIdx );
				++outBrokenBonds;
				++outCantileverBonds;
				++failedThisPass;
				brokenAreaM2 += bh.areaM2;
				breachWeightedCenterCm += bh.posCm() * bh.areaM2;
				breachWeightSum += bh.areaM2;
			}
		}
		if ( failedThisPass == 0u ) {
			brokeOnFinalPass = false;
			break;
		}
		brokeOnFinalPass = true;
	}

	if ( brokeOnFinalPass )
		lastSupported = bitsetBfs( ad.anchoredMask(), ad.intactCells(), liveAdj );
	return lastSupported;
}

template <class Adapter>
inline void buildDetachedIslandsCore( Adapter& ad, Bitset128 newlyDetached, V3 localHitCm, V3 localImpulse,
									  double rigidEnergyBudgetJ, const DestructionStyle& style,
									  const DebrisLodBudget& budget, FractureResult& out,
									  float& outDetachedFaceAreaM2 ) noexcept {
	outDetachedFaceAreaM2 = 0.f;
	double totalDetachedMass = 0.0;
	for ( Bitset128 m = newlyDetached; m.any(); ) {
		const uint32_t ci = m.popLsb();
		totalDetachedMass += ad.cellMoment( ci ).mass;
	}
	if ( totalDetachedMass <= 1.e-6 )
		return;

	struct IslandScratch {
		uint32_t cellOffset = 0u;
		uint32_t cellCount = 0u;
		uint32_t islandId = 0u;
		double mass = 0.0;
		double I[3][3]{};
		double invSelfI[3]{};
		V3 comLocalCm{};
		V3 halfExt{};
		double proxAtt = 1.0;
		V3 vLocalMps{};
		V3 omegaImpRadS{};
		V3 omegaPeelRadS{};
	};

	uint16_t allIslandCells[kMaxStructuralCells];
	IslandScratch islands[kMaxStructuralCells];
	uint32_t cellCursor = 0u;
	uint32_t islandCount = 0u;

	Bitset128 remaining = newlyDetached;
	const Bitset128* const liveAdj = ad.liveAdj();
	constexpr double kProxSigmaM = 0.65;

	// Pass 1: Partition detached cells into connected rigid islands and compute exact inertia + hit proximity.
	while ( remaining.any() && islandCount < kMaxStructuralCells ) {
		const uint32_t seedCell = remaining.popLsb();
		const uint32_t startOff = cellCursor;

		// Fast-path 1-cell detached islands without BFS loop; multi-cell uses pure register Bitset128 BFS!
		const Bitset128 seedNbrs = liveAdj[seedCell] & remaining;
		if ( !seedNbrs.any() ) {
			allIslandCells[cellCursor++] = uint16_t( seedCell );
		} else {
			Bitset128 islandMask = seedNbrs;
			islandMask.set( seedCell );
			remaining &= ~seedNbrs;
			Bitset128 frontier = seedNbrs;
			while ( frontier.any() ) {
				const uint32_t u = frontier.popLsb();
				const Bitset128 next = liveAdj[u] & remaining;
				if ( next.any() ) {
					islandMask |= next;
					remaining &= ~next;
					frontier |= next;
				}
			}
			for ( Bitset128 m = islandMask; m.any(); )
				allIslandCells[cellCursor++] = uint16_t( m.popLsb() );
		}

		const uint32_t tail = cellCursor - startOff;
		IslandScratch& sc = islands[islandCount++];
		sc.cellOffset = startOff;
		sc.cellCount = tail;
		sc.islandId = ad.allocIslandSerial();

		V3 bMin{ 1.e9f, 1.e9f, 1.e9f };
		V3 bMax{ -1.e9f, -1.e9f, -1.e9f };
		if ( tail == 1u ) {
			const uint16_t ci = allIslandCells[startOff];
			const auto& c = ad.cell( ci );
			const auto& cm = ad.cellMoment( ci );
			sc.mass = cm.mass;
			sc.comLocalCm = c.posCm();
			sc.halfExt = c.halfCm();
			bMin = sc.comLocalCm - sc.halfExt;
			bMax = sc.comLocalCm + sc.halfExt;
			sc.I[0][0] = cm.selfI00;
			sc.I[1][1] = cm.selfI11;
			sc.I[2][2] = cm.selfI22;
			sc.invSelfI[0] = cm.invSelfI00;
			sc.invSelfI[1] = cm.invSelfI11;
			sc.invSelfI[2] = cm.invSelfI22;
		} else {
			// Single-pass double-precision Steiner parallel-axis inertia tensor!
			double cx = 0.0, cy = 0.0, cz = 0.0;
			double s00 = 0.0, s11 = 0.0, s22 = 0.0;
			double s01 = 0.0, s02 = 0.0, s12 = 0.0;
			for ( uint32_t k = 0u; k < tail; ++k ) {
				const uint16_t ci = allIslandCells[startOff + k];
				const auto& c = ad.cell( ci );
				const auto& cm = ad.cellMoment( ci );
				sc.mass += cm.mass;
				cx += cm.mxCm;
				cy += cm.myCm;
				cz += cm.mzCm;
				s00 += cm.i00Orig;
				s11 += cm.i11Orig;
				s22 += cm.i22Orig;
				s01 += cm.i01Orig;
				s02 += cm.i02Orig;
				s12 += cm.i12Orig;
				bMin = simd_min( bMin, c.posCm() - c.halfCm() );
				bMax = simd_max( bMax, c.posCm() + c.halfCm() );
			}
			const double invM = 1.0 / sc.mass;
			const double comXCm = cx * invM;
			const double comYCm = cy * invM;
			const double comZCm = cz * invM;
			sc.comLocalCm = V3{ float( comXCm ), float( comYCm ), float( comZCm ) };
			sc.halfExt = ( bMax - bMin ) * 0.5f;

			const double barX = comXCm * 0.01;
			const double barY = comYCm * 0.01;
			const double barZ = comZCm * 0.01;
			sc.I[0][0] = s00 - sc.mass * ( barY * barY + barZ * barZ );
			sc.I[1][1] = s11 - sc.mass * ( barX * barX + barZ * barZ );
			sc.I[2][2] = s22 - sc.mass * ( barX * barX + barY * barY );
			const double off01 = sc.mass * barX * barY - s01;
			const double off02 = sc.mass * barX * barZ - s02;
			const double off12 = sc.mass * barY * barZ - s12;
			sc.I[0][1] = sc.I[1][0] = off01;
			sc.I[0][2] = sc.I[2][0] = off02;
			sc.I[1][2] = sc.I[2][1] = off12;
		}

		// Local impulse attenuation based on distance from impact point to island AABB.
		const V3 closestCm = simd_min( bMax, simd_max( bMin, localHitCm ) );
		const double distM = double( simd_length( ( localHitCm - closestCm ) * 0.01f ) );
		const double u = distM / kProxSigmaM;
		sc.proxAtt = std::max( 1.e-6, std::exp( -0.5 * u * u ) );
	}

	// Pass 2: Conserve total linear impact momentum sum(m_k * v_k) == localImpulse while localizing
	// impulse near the strike within the impact kinetic energy budget.
	const double impMagSq = double( simd_length_squared( localImpulse ) );
	const double eMinLin = 0.5 * impMagSq / totalDetachedMass;
	auto evalLinKeForLambda = [&]( double lam ) noexcept -> double {
		double sumW = 0.0;
		double sumW2OverM = 0.0;
		for ( uint32_t idx = 0u; idx < islandCount; ++idx ) {
			const double w = islands[idx].mass * ( ( 1.0 - lam ) + lam * islands[idx].proxAtt );
			sumW += w;
			sumW2OverM += ( w * w ) / islands[idx].mass;
		}
		if ( sumW <= 1.e-12 )
			return 0.0;
		return 0.5 * impMagSq * ( sumW2OverM / ( sumW * sumW ) );
	};

	double chosenLam = 0.0;
	double linScale = 1.0;
	if ( impMagSq > 1.e-12 ) {
		if ( rigidEnergyBudgetJ >= eMinLin ) {
			const double targetLinJ = std::max( eMinLin, 0.85 * rigidEnergyBudgetJ );
			if ( evalLinKeForLambda( 1.0 ) <= targetLinJ ) {
				chosenLam = 1.0;
			} else {
				double lo = 0.0, hi = 1.0;
				for ( int iter = 0; iter < 16; ++iter ) {
					const double mid = 0.5 * ( lo + hi );
					if ( evalLinKeForLambda( mid ) <= targetLinJ )
						lo = mid;
					else
						hi = mid;
				}
				chosenLam = lo;
			}
			linScale = 1.0;
		} else {
			chosenLam = 0.0;
			linScale = ( eMinLin > 1.e-12 ) ? std::sqrt( std::max( 0.0, rigidEnergyBudgetJ ) / eMinLin ) : 0.0;
		}
	}

	double sumWeights = 0.0;
	for ( uint32_t idx = 0u; idx < islandCount; ++idx )
		sumWeights += islands[idx].mass * ( ( 1.0 - chosenLam ) + chosenLam * islands[idx].proxAtt );
	const double invSumWeights = ( sumWeights > 1.e-12 ) ? ( 1.0 / sumWeights ) : 0.0;

	// Pass 3: Apply linear impulses, exact impact angular momentum (scaled independently of linear velocity
	// if needed to fit remaining energy budget), and energy-independent gravitational cantilever tip.
	double totalLinKe = 0.0;
	double totalRotKeImp = 0.0;
	for ( uint32_t idx = 0u; idx < islandCount; ++idx ) {
		IslandScratch& sc = islands[idx];
		const double w = sc.mass * ( ( 1.0 - chosenLam ) + chosenLam * sc.proxAtt );
		const double impShare = w * invSumWeights;
		const V3 islandImp = localImpulse * float( impShare * linScale );
		sc.vLocalMps = islandImp * float( 1.0 / sc.mass );
		totalLinKe += 0.5 * sc.mass * double( simd_length_squared( sc.vLocalMps ) );

		const V3 rHitM = ( localHitCm - sc.comLocalCm ) * 0.01f;
		const V3 impAngImp = simd_cross( rHitM, islandImp );
		if ( sc.cellCount == 1u ) {
			sc.omegaImpRadS = V3{ float( double( impAngImp.x ) * sc.invSelfI[0] ),
								  float( double( impAngImp.y ) * sc.invSelfI[1] ),
								  float( double( impAngImp.z ) * sc.invSelfI[2] ) };
			totalRotKeImp += 0.5 * ( sc.I[0][0] * double( sc.omegaImpRadS.x ) * double( sc.omegaImpRadS.x ) +
									 sc.I[1][1] * double( sc.omegaImpRadS.y ) * double( sc.omegaImpRadS.y ) +
									 sc.I[2][2] * double( sc.omegaImpRadS.z ) * double( sc.omegaImpRadS.z ) );
		} else {
			sc.omegaImpRadS = solveInertia3x3( sc.I, impAngImp );
			totalRotKeImp +=
				0.5 * ( double( sc.omegaImpRadS.x ) *
							( sc.I[0][0] * sc.omegaImpRadS.x + sc.I[0][1] * sc.omegaImpRadS.y +
							  sc.I[0][2] * sc.omegaImpRadS.z ) +
						double( sc.omegaImpRadS.y ) *
							( sc.I[1][0] * sc.omegaImpRadS.x + sc.I[1][1] * sc.omegaImpRadS.y +
							  sc.I[1][2] * sc.omegaImpRadS.z ) +
						double( sc.omegaImpRadS.z ) *
							( sc.I[2][0] * sc.omegaImpRadS.x + sc.I[2][1] * sc.omegaImpRadS.y +
							  sc.I[2][2] * sc.omegaImpRadS.z ) );
		}

		// Gravitational cantilever collapse tip: powered by gravity over the island's own footprint,
		// strictly independent of impact.energyJ and never borrowing from impact linear momentum!
		if ( out.cantileverCollapseBonds > 0 ) {
			const float dxM = ( sc.comLocalCm.x - localHitCm.x ) * 0.01f;
			const float dyM = ( sc.comLocalCm.y - localHitCm.y ) * 0.01f;
			const float distXYM = std::hypot( dxM, dyM );
			if ( distXYM > 1.e-4f ) {
				const float ownLeverM = std::clamp( std::max( sc.halfExt.x, sc.halfExt.y ) * 0.01f, 0.05f, 0.35f );
				const float armM = std::min( distXYM, ownLeverM );
				const V3 peelArmM{ ( dxM / distXYM ) * armM, ( dyM / distXYM ) * armM, 0.f };
				const V3 gravImpulse{ 0.f, 0.f, -float( sc.mass * engine::physics::rigid::gravitySI * 0.025 ) };
				const V3 peelAngImp = simd_cross( peelArmM, gravImpulse );
				if ( sc.cellCount == 1u ) {
					sc.omegaPeelRadS = V3{ float( double( peelAngImp.x ) * sc.invSelfI[0] ),
										   float( double( peelAngImp.y ) * sc.invSelfI[1] ),
										   float( double( peelAngImp.z ) * sc.invSelfI[2] ) };
				} else {
					sc.omegaPeelRadS = solveInertia3x3( sc.I, peelAngImp );
				}
			}
		}
	}

	const double remRotBudgetJ = std::max( 0.0, rigidEnergyBudgetJ - totalLinKe );
	double rotScale = 1.0;
	if ( totalRotKeImp > remRotBudgetJ && totalRotKeImp > 1.e-9 )
		rotScale = std::sqrt( remRotBudgetJ / totalRotKeImp );
	out.debrisKineticJ += float( totalLinKe + totalRotKeImp * rotScale * rotScale );

	// Emit rigid island motion, per-cell kinematics, opening area, and LOD-budgeted debris events.
	uint32_t motionCursor = 0u;
	for ( uint32_t idx = 0u; idx < islandCount; ++idx ) {
		const IslandScratch& sc = islands[idx];
		const V3 omegaLocalRadS = sc.omegaImpRadS * float( rotScale ) + sc.omegaPeelRadS;
		const V3 worldVelMps = ad.toWorldDir( sc.vLocalMps ) * style.debrisVelocityScale;
		const V3 worldOmegaRadS = ad.toWorldDir( omegaLocalRadS ) * style.angularSpinScale;
		const V3 worldComCm = ad.toWorldPoint( sc.comLocalCm );

		if ( sc.cellCount == 1u ) {
			const uint16_t ci = allIslandCells[sc.cellOffset];
			ad.setCellIsland( ci, uint16_t( sc.islandId & 0xFFFFu ) );
			if ( motionCursor < kMaxStructuralCells ) {
				out.detachedCellMotion.writeAt( motionCursor++,
												DetachedCellKinematics{ ci, uint16_t( sc.islandId & 0xFFFFu ),
																		worldComCm, worldVelMps, worldOmegaRadS,
																		float( sc.mass ) } );
			}
		} else {
			for ( uint32_t k = 0u; k < sc.cellCount; ++k ) {
				const uint16_t ci = allIslandCells[sc.cellOffset + k];
				ad.setCellIsland( ci, uint16_t( sc.islandId & 0xFFFFu ) );
				if ( motionCursor < kMaxStructuralCells ) {
					const auto& c = ad.cell( ci );
					const V3 rWorldM = ad.toWorldDir( ( c.posCm() - sc.comLocalCm ) * 0.01f );
					const V3 cellVelMps = worldVelMps + simd_cross( worldOmegaRadS, rWorldM );
					out.detachedCellMotion.writeAt( motionCursor++,
													DetachedCellKinematics{ ci, uint16_t( sc.islandId & 0xFFFFu ),
																			ad.toWorldPoint( c.posCm() ), cellVelMps,
																			worldOmegaRadS, c.massKg } );
				}
			}
		}

		// Accumulate exact opening face area for ALL detached islands even when LOD budget caps emitted rigid bodies!
		const float ax = ( sc.halfExt.y * 0.02f ) * ( sc.halfExt.z * 0.02f );
		const float ay = ( sc.halfExt.x * 0.02f ) * ( sc.halfExt.z * 0.02f );
		const float az = ( sc.halfExt.x * 0.02f ) * ( sc.halfExt.y * 0.02f );
		outDetachedFaceAreaM2 += std::max( { ax, ay, az } );

		if ( out.detachedIslandCount < kMaxDetachedIslands &&
			 out.detachedIslandCount < budget.maxActiveRigidIslands ) {
			DebrisDetachedEvent ev{};
			ev.structureId = ad.id();
			ev.islandId = sc.islandId;
			ev.worldPosCm[0] = worldComCm.x;
			ev.worldPosCm[1] = worldComCm.y;
			ev.worldPosCm[2] = worldComCm.z;
			ev.halfExtCm[0] = sc.halfExt.x;
			ev.halfExtCm[1] = sc.halfExt.y;
			ev.halfExtCm[2] = sc.halfExt.z;
			ev.linearVelMps[0] = worldVelMps.x;
			ev.linearVelMps[1] = worldVelMps.y;
			ev.linearVelMps[2] = worldVelMps.z;
			ev.angularVelRadS[0] = worldOmegaRadS.x;
			ev.angularVelRadS[1] = worldOmegaRadS.y;
			ev.angularVelRadS[2] = worldOmegaRadS.z;
			ev.massKg = float( sc.mass );
			ev.inertiaDiagKgM2[0] = float( sc.I[0][0] );
			ev.inertiaDiagKgM2[1] = float( sc.I[1][1] );
			ev.inertiaDiagKgM2[2] = float( sc.I[2][2] );
			ev.hangTimeGravityScale = style.hangTimeGravityScale;
			ev.materialKind = static_cast<uint8_t>( ad.cell( allIslandCells[sc.cellOffset] ).material );
			ev.lodTier = budget.selectLod( worldComCm );
			ev.cellCount = uint16_t( sc.cellCount );
			out.detachedIslands.writeAt( out.detachedIslandCount++, ev );
		} else {
			++out.droppedIslandCount;
		}
	}
}

template <class Adapter>
inline void emitBreachAndDustCore( Adapter& ad, V3 localHitCm, V3 localNormal, float brokenAreaM2,
								   float detachedFaceAreaM2, V3 breachWeightedCenterCm, float breachWeightSum,
								   const DestructionStyle& style, const DebrisLodBudget& budget,
								   FractureResult& out ) noexcept {
	const V3 breachLocal =
		( breachWeightSum > 1.e-5f ) ? ( breachWeightedCenterCm * ( 1.f / breachWeightSum ) ) : localHitCm;
	const V3 breachWorld = ad.toWorldPoint( breachLocal );
	const V3 normalWorld = combat::safeNormalize( ad.toWorldDir( localNormal ) );

	const float openingAreaM2 = std::max( brokenAreaM2 * 0.5f, detachedFaceAreaM2 );
	ad.currentBreachAreaM2() += openingAreaM2;
	const float shelterDenom = std::max( 0.25f, ad.totalInitialShelterAreaM2() );
	const float fracOpened = combat::clamp01( openingAreaM2 / shelterDenom );

	out.breached = ( openingAreaM2 > 0.02f ) || ( out.detachedCells > 0 );
	out.breachEvent.structureId = ad.id();
	out.breachEvent.breachCenterCm[0] = breachWorld.x;
	out.breachEvent.breachCenterCm[1] = breachWorld.y;
	out.breachEvent.breachCenterCm[2] = breachWorld.z;
	out.breachEvent.breachNormal[0] = normalWorld.x;
	out.breachEvent.breachNormal[1] = normalWorld.y;
	out.breachEvent.breachNormal[2] = normalWorld.z;
	out.breachEvent.openingAreaM2 = openingAreaM2;
	out.breachEvent.shelterLossDelta = fracOpened;
	out.breachEvent.gasVentilationDelta = combat::clamp01( fracOpened * 1.25f );
	out.breachEvent.navPermeabilityDelta = combat::clamp01( openingAreaM2 * ( 1.f / 1.40f ) );
	out.breachEvent.brokenBondCount = out.brokenBonds;
	out.breachEvent.detachedCellCount = out.detachedCells;

	if ( out.fractureWorkJ > 0.5f ) {
		if ( budget.maxDustEventsPerImpact > 0 && out.dustEventCount < kMaxDustEventsPerImpact &&
			 out.dustEventCount < budget.maxDustEventsPerImpact ) {
			const StructuralMaterialKind mat =
				( out.detachedIslandCount > 0 )
					? static_cast<StructuralMaterialKind>( out.detachedIslands[0].materialKind )
					: ad.cell( 0 ).material;
			const auto mp = materialProps( mat );
			DestructionDustEvent dust{};
			dust.structureId = ad.id();
			dust.worldPosCm[0] = breachWorld.x;
			dust.worldPosCm[1] = breachWorld.y;
			dust.worldPosCm[2] = breachWorld.z;
			dust.normal[0] = normalWorld.x;
			dust.normal[1] = normalWorld.y;
			dust.normal[2] = normalWorld.z;
			dust.fractureWorkJ = out.fractureWorkJ;
			dust.plumeRadiusCm =
				std::clamp( ( 22.f + std::sqrt( out.fractureWorkJ ) * 5.2f ) * style.dustPlumeScale, 15.f, 420.f );
			dust.dustMassKg =
				std::clamp( out.fractureWorkJ * mp.spallDustRatio * 0.025f * style.dustPlumeScale, 0.01f, 35.f );
			dust.velocityMps = std::clamp(
				std::sqrt( ( 2.f * std::max( 0.1f, out.dustWorkJ ) ) / std::max( 0.02f, dust.dustMassKg ) ) *
					style.debrisVelocityScale,
				0.5f, 24.f );
			dust.materialKind = static_cast<uint8_t>( mat );
			dust.isSplinter = mp.emitsSplinters ? uint8_t( 1 ) : uint8_t( 0 );
			const uint8_t lod = budget.selectLod( breachWorld );
			const float lodScale = ( lod == 0 ) ? 1.0f : ( lod == 1 ? 0.55f : 0.25f );
			dust.particleBudgetHint = static_cast<uint16_t>(
				std::clamp( ( 16.f + out.fractureWorkJ * 0.65f * style.dustPlumeScale ) * lodScale, 6.f, 512.f ) );
			out.dustEvents.writeAt( out.dustEventCount++, dust );
		} else {
			++out.droppedDustEventCount;
		}
	}
}

template <class Adapter>
inline fx::Result<fx::Unit, DestructionError>
solveImpactCore( Adapter& ad, const StructuralImpact& impact, FractureResult& out,
				 const DestructionStyle& style, const DebrisLodBudget& budget ) noexcept {
#if defined( __aarch64__ )
	{
		const float fMax = std::numeric_limits<float>::max();
		const float32x4_t fMaxV = vdupq_n_f32( fMax );
		const float32x4_t st0 = vld1q_f32( &style.debrisVelocityScale );
		uint32x4_t ok = vandq_u32( vcgeq_f32( st0, float32x4_t{ 0.f, 0.1f, 0.f, 0.f } ),
								   vcleq_f32( st0, float32x4_t{ 10.f, 6.f, 12.f, 10.f } ) );
		const float32x4_t vPos = { impact.worldPosCm.x, impact.worldPosCm.y, impact.worldPosCm.z,
								   impact.blastRadiusCm };
		const float32x4_t vImp = { impact.impulseNs.x, impact.impulseNs.y, impact.impulseNs.z,
								   style.hangTimeGravityScale };
		const float nLenSq = simd_length_squared( impact.normal );
		const float32x4_t sc = { impact.energyJ, nLenSq, style.hangTimeGravityScale, 0.f };
		ok = vandq_u32( ok, vcleq_f32( vabsq_f32( vPos ), fMaxV ) );
		ok = vandq_u32( ok, vcleq_f32( vabsq_f32( vImp ), fMaxV ) );
		ok = vandq_u32( ok, vandq_u32( vcgeq_f32( sc, float32x4_t{ 0.f, 0.90f, 0.1f, 0.f } ),
									   vcleq_f32( sc, float32x4_t{ fMax, 1.10f, 4.f, 1.f } ) ) );
		if ( __builtin_expect( vminvq_u32( ok ) != 0xFFFFFFFFu, 0 ) ) {
			if ( !style.valid() )
				return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::InvalidStyle );
			if ( !combat::isFiniteVec3( impact.worldPosCm ) || !combat::isFiniteVec3( impact.impulseNs ) ||
				 !combat::isFiniteFloat( impact.energyJ ) || !combat::isFiniteFloat( impact.blastRadiusCm ) )
				return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::NonFiniteInput );
			if ( !combat::validUnitNormal( impact.normal ) )
				return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::InvalidNormal );
			return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::NegativeEnergy );
		}
	}
#else
	if ( !style.valid() )
		return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::InvalidStyle );
	if ( !combat::isFiniteVec3( impact.worldPosCm ) || !combat::isFiniteVec3( impact.impulseNs ) ||
		 !combat::isFiniteFloat( impact.energyJ ) || !combat::isFiniteFloat( impact.blastRadiusCm ) )
		return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::NonFiniteInput );
	if ( !combat::validUnitNormal( impact.normal ) )
		return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::InvalidNormal );
	if ( impact.energyJ < 0.f )
		return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::NegativeEnergy );
#endif

	out.resetHeader( ad.id(), impact.energyJ );

	const uint32_t nCells = ad.cellCount();
	if ( impact.energyJ <= 0.f || nCells == 0u )
		return fx::Result<fx::Unit, DestructionError>::success( fx::Unit{} );

	const V3 localHitCm = ad.toLocalPoint( impact.worldPosCm );
	const V3 localNormal = combat::safeNormalize( ad.toLocalDir( impact.normal ) );
	const V3 localImpulse = ad.toLocalDir( impact.impulseNs );
	const float localImpMagSq = simd_length_squared( localImpulse );

	struct WaveNode {
		uint16_t cell;
		uint8_t hop;
		float attenuation;
	};
	WaveNode queue[kMaxStructuralCells];
	Bitset128 visited{};
	uint32_t qHead = 0, qTail = 0;

	const Bitset128 wasIntact = ad.intactCells();
	uint32_t primaryCell = kMaxStructuralCells;
	float bestDistSq = 1.e30f;

	const bool isShockwave = ( impact.modality == combat::HitModality::Shockwave );
	const float shockR = isShockwave ? std::max( 25.f, impact.blastRadiusCm ) : 0.f;
	const float shockRSq = shockR * shockR;
	const float invShockScale = isShockwave ? ( 1.f / ( shockR * 0.65f ) ) : 0.f;

	// 1. 4-Wide NEON AoSoA-4 AABB distance search with exact lowest-index tie-breaking & dSq == 0 early exit!
#if defined( __aarch64__ )
	{
		const CellAabbQuad4* const aabbs = ad.cellAabbQuads();
		const float32x4_t hx = vdupq_n_f32( localHitCm.x );
		const float32x4_t hy = vdupq_n_f32( localHitCm.y );
		const float32x4_t hz = vdupq_n_f32( localHitCm.z );
		const float32x4_t infV = vdupq_n_f32( 1.e30f );
		const uint32x4_t laneBit = { 1u, 2u, 4u, 8u };

		for ( uint32_t base = 0; base < nCells; base += 4u ) {
			const uint32_t intact4 = uint32_t( ( wasIntact.w[base >> 6] >> ( base & 63u ) ) & 0xFu );
			if ( intact4 == 0u )
				continue;
			const auto& q = aabbs[base >> 2];
			const float32x4_t cx = vminq_f32( vmaxq_f32( hx, vld1q_f32( q.minX ) ), vld1q_f32( q.maxX ) );
			const float32x4_t cy = vminq_f32( vmaxq_f32( hy, vld1q_f32( q.minY ) ), vld1q_f32( q.maxY ) );
			const float32x4_t cz = vminq_f32( vmaxq_f32( hz, vld1q_f32( q.minZ ) ), vld1q_f32( q.maxZ ) );
			const float32x4_t dx = vsubq_f32( hx, cx );
			const float32x4_t dy = vsubq_f32( hy, cy );
			const float32x4_t dz = vsubq_f32( hz, cz );
			float32x4_t dSqV = vfmaq_f32( vfmaq_f32( vmulq_f32( dx, dx ), dy, dy ), dz, dz );
			if ( intact4 != 0xFu ) {
				const uint32x4_t mOk = vtstq_u32( vdupq_n_u32( intact4 ), laneBit );
				dSqV = vbslq_f32( mOk, dSqV, infV );
			}
			const float blockMin = vminvq_f32( dSqV );
			if ( blockMin < bestDistSq ) {
				alignas( 16 ) float dArr[4];
				vst1q_f32( dArr, dSqV );
				for ( uint32_t k = 0; k < 4u; ++k ) {
					if ( dArr[k] < bestDistSq ) {
						bestDistSq = dArr[k];
						primaryCell = base + k;
					}
				}
				if ( !isShockwave && bestDistSq == 0.f )
					break;
			}
			if ( isShockwave && blockMin <= shockRSq ) {
				alignas( 16 ) float dArr[4];
				vst1q_f32( dArr, dSqV );
				for ( uint32_t k = 0; k < 4u; ++k ) {
					if ( ( intact4 & ( 1u << k ) ) && dArr[k] <= shockRSq && qTail < kMaxStructuralCells ) {
						const uint32_t ci = base + k;
						const float att = 1.f / ( 1.f + std::sqrt( dArr[k] ) * invShockScale );
						visited.set( ci );
						queue[qTail++] = { uint16_t( ci ), 0, att };
					}
				}
			}
		}
	}
#else
	for ( Bitset128 m = wasIntact; m.any(); ) {
		const uint32_t i = m.popLsb();
		const auto& ci = ad.cell( i );
		const V3 c = ci.posCm();
		const V3 h = ci.halfCm();
		const V3 clamped = simd_min( simd_max( localHitCm, c - h ), c + h );
		const float dSq = simd_length_squared( localHitCm - clamped );
		if ( dSq < bestDistSq ) {
			bestDistSq = dSq;
			primaryCell = i;
			if ( !isShockwave && bestDistSq == 0.f )
				break;
		}
		if ( isShockwave && dSq <= shockRSq && qTail < kMaxStructuralCells ) {
			const float att = 1.f / ( 1.f + std::sqrt( dSq ) * invShockScale );
			visited.set( i );
			queue[qTail++] = { uint16_t( i ), 0, att };
		}
	}
#endif

	if ( primaryCell >= nCells )
		return fx::Result<fx::Unit, DestructionError>::success( fx::Unit{} );

	if ( !isShockwave ) {
		if ( bestDistSq > 45.f * 45.f )
			return fx::Result<fx::Unit, DestructionError>::success( fx::Unit{} );
		visited.set( primaryCell );
		queue[qTail++] = { uint16_t( primaryCell ), 0, 1.0f };
	}

	// 2. Bounded Wavefront Stress Propagation across CSR adjacency (Zero-Div Precomputed BondHot!)
	double remainingEnergyJ = double( impact.energyJ );
	Bitset384 bondProcessed{};
	float newlyBrokenBondAreaM2 = 0.f;
	V3 breachWeightedCenterCm{};
	float breachWeightSum = 0.f;
	const float dramaBoost = style.cascadeDramaScale;
	const float dramaBoostSq = dramaBoost * dramaBoost;

	const bool modIsCut = ( impact.modality == combat::HitModality::Cut );
	const bool modIsThrust = ( impact.modality == combat::HitModality::Thrust );
	float baseTensionMult = 1.0f;
	float baseShearMult = 1.0f;
	if ( impact.modality == combat::HitModality::Blunt ) {
		baseTensionMult = 1.25f;
		baseShearMult = 1.20f;
	} else if ( impact.modality == combat::HitModality::Shockwave ) {
		baseTensionMult = 1.45f;
		baseShearMult = 1.15f;
	} else if ( modIsCut ) {
		baseTensionMult = 0.85f;
	}

	bool hasAnyDamaged = ad.hasAnyDamagedBonds();

	while ( qHead < qTail && remainingEnergyJ > 1.e-4 ) {
		const WaveNode node = queue[qHead++];
		const auto& cell = ad.cell( node.cell );
		const float cellHopAtt = kHopAttenuationLut[static_cast<size_t>( cell.material )];
		const float att = node.attenuation;
		const float waveImpSq = localImpMagSq * ( att * att );
		const bool useWaveImp = ( waveImpSq > 1.e-8f );
		const V3 effImp =
			useWaveImp
				? ( localImpulse * att )
				: ( ( -localNormal ) *
					( std::sqrt( 2.f * cell.massKg * std::max( 0.f, float( remainingEnergyJ ) ) ) * att ) );
		const float effImpSq = useWaveImp ? waveImpSq : simd_length_squared( effImp );

		const float nodeTensionMult = modIsThrust ? ( node.hop == 0 ? 1.65f : 0.45f ) : baseTensionMult;
		const float nodeShearMult = modIsThrust ? ( node.hop == 0 ? 1.55f : 0.45f ) : baseShearMult;
		const float nodeShearMultSq = nodeShearMult * nodeShearMult;
		const float bendMultSq = ( nodeTensionMult * 0.55f ) * ( nodeTensionMult * 0.55f );

		const uint32_t adjEnd = cell.firstAdj + cell.adjCount;
		for ( uint32_t ai = cell.firstAdj; ai < adjEnd; ++ai ) {
			const auto& ae = ad.adjEntry( ai );
			const uint16_t bIdx = ae.bondIndex;
			const uint16_t nbr = ae.neighborCell;
			if ( !ad.intactBonds().test( bIdx ) || !ad.intactCells().test( nbr ) || bondProcessed.test( bIdx ) )
				continue;
			bondProcessed.set( bIdx );

			const auto& bh = ad.bondHot( bIdx );

			// Axis-aligned bond normal projection -> zero dot product & zero shear sqrt!
			const uint8_t nCode = bh.normalCode();
			const uint32_t axis = nCode >> 1;
			const bool negateAxis = ( ( nCode & 1u ) ^ ( bh.cellA != node.cell ? 1u : 0u ) ) != 0u;
			const float rawAxial = effImp[axis];
			const float axialNs = negateAxis ? -rawAxial : rawAxial;
			const float shearSq = std::max( 0.f, effImpSq - axialNs * axialNs );

			const V3 armM = ( localHitCm - bh.posCm() ) * 0.01f;
			const V3 momentNms = simd_cross( armM, effImp );
			const float momentMagSq = simd_length_squared( momentNms );

			const float modShearMultSq = modIsCut ? bh.cutShearMultSq : nodeShearMultSq;
			const float bDamage = hasAnyDamaged ? ad.bondDamageVal( bIdx ) : 0.f;
			const float fatigueFactor = ( bDamage == 0.f ) ? 1.f : std::max( 0.15f, 1.f - 0.68f * bDamage );

			if ( bh.interfaceMat == StructuralMaterialKind::CastWroughtIron ) {
				const auto& bond = ad.bond( bIdx );
				const auto bm = materialProps( bh.interfaceMat );
				const float normalStressPa = axialNs * bond.invPulseArea;
				const float shearStressSq = shearSq * ( bond.invPulseArea * bond.invPulseArea );
				const float bendStressPa = std::sqrt( momentMagSq ) * bond.invPulseSecMod;
				const float sigN = std::fabs( normalStressPa ) + bendStressPa * 0.85f;
				const float sigEqSq = sigN * sigN + 3.f * shearStressSq * modShearMultSq;
				const float yieldPa = bm.yieldStrengthMPa * 1.e6f * bond.strengthScale * fatigueFactor;
				const float yieldDenom = std::max( 1.e3f, yieldPa );
				const float utilSq = ( sigEqSq / ( yieldDenom * yieldDenom ) ) * dramaBoostSq;

				if ( utilSq > 0.72f * 0.72f ) {
					const float utilization = std::sqrt( utilSq );
					const float overStress = std::max( 0.05f, utilization - 0.65f );
					float bPlastic = ad.bondPlasticVal( bIdx );
					const float remDuctility = std::max( 0.f, bm.fracturePlasticStrain - bPlastic );
					const float dStrain = std::min(
						remDuctility, std::min( bm.fracturePlasticStrain * 0.85f, overStress * 0.045f ) );
					if ( dStrain > 1.e-6f ) {
						const float charDimM = std::max(
							0.04f, ( cell.halfExtCm[0] + cell.halfExtCm[1] + cell.halfExtCm[2] ) * 0.00667f );
						const float hingeVolM3 = bh.areaM2 * std::max( 0.012f, charDimM * 0.25f );
						const double plasticDemandJ =
							double( yieldPa ) * double( dStrain ) * double( hingeVolM3 );
						const double paidPlasticJ =
							std::min( remainingEnergyJ, std::max( 2.0, plasticDemandJ ) );
						const float realizedFraction =
							( plasticDemandJ > 1.e-6 ) ? float( std::min( 1.0, paidPlasticJ / plasticDemandJ ) )
													   : 1.f;
						const float actualStrain = dStrain * realizedFraction;
						bPlastic += actualStrain;
						ad.setBondPlastic( bIdx, bPlastic );
						ad.markBondYielded( bIdx );
						ad.addCellPlasticBend( node.cell, actualStrain * 1.6f );
						ad.addCellPlasticBend( nbr, actualStrain * 1.6f );
						remainingEnergyJ -= paidPlasticJ;
						out.plasticWorkJ += float( paidPlasticJ );
						++out.yieldedBonds;
					}

					if ( bPlastic >= bm.fracturePlasticStrain - 1.e-5f ) {
						const double remFractureJ =
							double( bh.fractureWorkJ ) * double( std::max( 0.05f, 1.f - bDamage ) );
						if ( remainingEnergyJ >= remFractureJ * 0.25 ) {
							const double paidJ = std::min( remainingEnergyJ, remFractureJ );
							remainingEnergyJ -= paidJ;
							out.fractureWorkJ += float( paidJ );
							ad.breakBond( bIdx );
							++out.brokenBonds;
							newlyBrokenBondAreaM2 += bh.areaM2;
							breachWeightedCenterCm += bh.posCm() * bh.areaM2;
							breachWeightSum += bh.areaM2;
							continue;
						}
					}
				}
			} else {
				const float axialBase = ( axialNs < 0.f ) ? ( -axialNs * nodeTensionMult * bh.invAxialTensile )
														  : ( axialNs * bh.invAxialComp );
				float shearBaseSq = 0.f;
				if ( axialNs <= 0.f ) {
					shearBaseSq = shearSq * modShearMultSq * bh.invShearDenomBaseSq;
				} else {
					const float denom = bh.shearDenomBase + bh.frictionScale * axialNs;
					shearBaseSq = ( shearSq * modShearMultSq ) / ( denom * denom );
				}
				const float bendBaseSq = momentMagSq * bendMultSq * bh.invBendTensileSq;
				const float rawUtilSq =
					( axialBase * axialBase + shearBaseSq + bendBaseSq ) * ( bh.boostScaleSq * dramaBoostSq );
				const float fSq = fatigueFactor * fatigueFactor;

				const double remFractureJ =
					( bDamage == 0.f )
						? double( bh.fractureWorkJ )
						: ( double( bh.fractureWorkJ ) * double( std::max( 0.05f, 1.f - bDamage ) ) );

				// Zero-division, zero-sqrt instant fracture & sub-threshold rejection!
				if ( rawUtilSq >= fSq && remainingEnergyJ >= remFractureJ * 0.35 ) {
					const double paidJ = std::min( remainingEnergyJ, remFractureJ );
					remainingEnergyJ -= paidJ;
					out.fractureWorkJ += float( paidJ );
					ad.breakBond( bIdx );
					++out.brokenBonds;
					newlyBrokenBondAreaM2 += bh.areaM2;
					breachWeightedCenterCm += bh.posCm() * bh.areaM2;
					breachWeightSum += bh.areaM2;
					if ( bh.interfaceMat == StructuralMaterialKind::PlasterCeramic ) {
						ad.markCellSpalled( node.cell );
						ad.markCellSpalled( nbr );
					}
					continue;
				} else if ( rawUtilSq > ( 0.32f * 0.32f ) * fSq && remainingEnergyJ > 0.5 ) {
					const float utilization = std::sqrt( rawUtilSq ) / fatigueFactor;
					const float fracAdd = std::clamp( ( utilization - 0.30f ) * 0.48f, 0.05f, 0.55f );
					const double fatigueWorkJ = double( bh.fractureWorkJ ) * double( fracAdd );
					const double paidJ = std::min( remainingEnergyJ, fatigueWorkJ );
					const float realizedAdd =
						( fatigueWorkJ > 1.e-6 ) ? fracAdd * float( paidJ / fatigueWorkJ ) : 0.f;
					remainingEnergyJ -= paidJ;
					out.fractureWorkJ += float( paidJ );
					const float newDamage = std::min( 1.f, bDamage + realizedAdd );
					ad.setBondDamage( bIdx, newDamage );
					hasAnyDamaged = true;
					ad.addCellFatigue( node.cell, realizedAdd * 0.5f );
					ad.addCellFatigue( nbr, realizedAdd * 0.5f );
					if ( newDamage >= 0.999f ) {
						ad.breakBond( bIdx );
						++out.brokenBonds;
						newlyBrokenBondAreaM2 += bh.areaM2;
						breachWeightedCenterCm += bh.posCm() * bh.areaM2;
						breachWeightSum += bh.areaM2;
						continue;
					}
					++out.fatiguedBonds;
				}
			}

			if ( !visited.test( nbr ) && node.hop + 1 < kMaxWavefrontHops && qTail < kMaxStructuralCells ) {
				const float nextAtt = att * cellHopAtt;
				if ( nextAtt >= 0.08f ) {
					visited.set( nbr );
					queue[qTail++] = { nbr, uint8_t( node.hop + 1 ), nextAtt };
				}
			}
		}
	}

	// 3. Support Connectivity + Gravitational Cantilever Check (returns supported directly: 0 duplicate BFS!)
	Bitset128 supported{};
	if ( out.brokenBonds > 0u || out.yieldedBonds > 0u ) {
		supported = solveCantileverCore( ad, style.cascadeDramaScale, out.brokenBonds, out.yieldedBonds,
										 out.cantileverCollapseBonds, newlyBrokenBondAreaM2,
										 breachWeightedCenterCm, breachWeightSum );
	} else {
		supported = bitsetBfs( ad.anchoredMask(), ad.intactCells(), ad.liveAdj() );
	}

	// 4. Identify newly detached cells in 2 bitwise instructions!
	const Bitset128 newlyDetached = wasIntact & ( ~supported );
	if ( newlyDetached.any() ) {
		for ( Bitset128 m = newlyDetached; m.any(); ) {
			const uint32_t ci = m.popLsb();
			ad.detachCell( ci );
			++out.detachedCells;
		}
	}

	const double surplusAfterFractureJ = std::max( 0.0, remainingEnergyJ );
	const auto primaryProps = materialProps( ad.cell( primaryCell ).material );
	const double dustDemandJ = double( out.fractureWorkJ + out.plasticWorkJ ) *
							   double( primaryProps.spallDustRatio ) * double( style.dustPlumeScale );
	const double reservedDustJ = std::min( surplusAfterFractureJ * 0.15, dustDemandJ );
	out.dustWorkJ = float( reservedDustJ );
	const double rigidEnergyBudgetJ = std::max( 0.0, surplusAfterFractureJ - reservedDustJ );

	float detachedFaceAreaM2 = 0.f;
	if ( out.detachedCells > 0u ) {
		buildDetachedIslandsCore( ad, newlyDetached, localHitCm, localImpulse, rigidEnergyBudgetJ, style,
								  budget, out, detachedFaceAreaM2 );
	}

	if ( out.brokenBonds > 0u || out.detachedCells > 0u ) {
		emitBreachAndDustCore( ad, localHitCm, localNormal, newlyBrokenBondAreaM2, detachedFaceAreaM2,
							   breachWeightedCenterCm, breachWeightSum, style, budget, out );
	}

	return fx::Result<fx::Unit, DestructionError>::success( fx::Unit{} );
}

} // namespace detail

// ============================================================================
// Fixed-Capacity Zero-Allocation Destructible Structure
// ============================================================================
struct DestructibleStructure {
	uint32_t id = 0;
	uint32_t seed = 1;
	V3 worldOriginCm{};
	float yawRad = 0.f;
	float cosYaw = 1.f;
	float sinYaw = 0.f;

	// Local AABB for O(1) broadphase impact culling
	V3 localMinCm{ 1.e9f, 1.e9f, 1.e9f };
	V3 localMaxCm{ -1.e9f, -1.e9f, -1.e9f };
	float totalInitialShelterAreaM2 = 0.f;
	float currentBreachAreaM2 = 0.f;

	uint32_t cellCount = 0;
	uint32_t bondCount = 0;
	uint32_t adjCount = 0;
	uint32_t nextIslandSerial = 1;
	bool graphValid = false;

	// Register-resident bitsets maintained in O(1) on every bond break, fatigue, & cell detach
	Bitset128 anchoredMask{};
	Bitset128 intactCellMask{};
	Bitset384 intactBondMask{};
	Bitset384 damagedBondMask{};
	std::array<Bitset128, kMaxStructuralCells> liveAdjMask{};

	std::array<StructuralCell, kMaxStructuralCells> cells{};
	std::array<StructuralBond, kMaxStructuralBonds> bonds{};
	std::array<AdjEntry, kMaxStructuralAdj> adj{};

	// Precomputed Wave-2 hot tables built in finalizeGraph() (0 runtime divs/sqrts/AoS gathers!)
	std::array<CellAabbQuad4, kMaxStructuralCells / 4> cellAabbQuads{};
	std::array<CellCantPrecomp, kMaxStructuralCells> cellCant{};
	std::array<CellMomentPrecomp, kMaxStructuralCells> cellMoments{};
	std::array<BondHot, kMaxStructuralBonds> bondsHot{};

	void setPose( V3 originCm, float yawRadians = 0.f ) noexcept {
		worldOriginCm = originCm;
		yawRad = yawRadians;
		cosYaw = std::cos( yawRadians );
		sinYaw = std::sin( yawRadians );
	}

	V3 toLocalPoint( V3 worldCm ) const noexcept {
		const V3 rel = worldCm - worldOriginCm;
		return ( sinYaw == 0.f && cosYaw == 1.f ) ? rel : detail::unrotateYawZ( rel, cosYaw, sinYaw );
	}
	V3 toWorldPoint( V3 localCm ) const noexcept {
		if ( sinYaw == 0.f && cosYaw == 1.f )
			return worldOriginCm + localCm;
		return worldOriginCm + detail::rotateYawZ( localCm, cosYaw, sinYaw );
	}
	V3 toLocalDir( V3 worldDir ) const noexcept {
		return ( sinYaw == 0.f && cosYaw == 1.f ) ? worldDir : detail::unrotateYawZ( worldDir, cosYaw, sinYaw );
	}
	V3 toWorldDir( V3 localDir ) const noexcept {
		return ( sinYaw == 0.f && cosYaw == 1.f ) ? localDir : detail::rotateYawZ( localDir, cosYaw, sinYaw );
	}

	bool addCell( StructuralMaterialKind mat, V3 localCenterCm, V3 fullSizeCm, bool anchored = false,
				  V3 grainDir = V3{ 0.f, 0.f, 1.f }, bool loadBearing = true,
				  uint16_t shelterBits = 1u ) noexcept {
		if ( cellCount >= kMaxStructuralCells )
			return false;
		const V3 half = fullSizeCm * 0.5f;
		if ( !( half.x > 0.05f && half.y > 0.05f && half.z > 0.05f ) )
			return false;
		const auto props = materialProps( mat );
		const float volM3 = ( fullSizeCm.x * 0.01f ) * ( fullSizeCm.y * 0.01f ) * ( fullSizeCm.z * 0.01f );
		const V3 g = combat::safeNormalize( grainDir, V3{ 0.f, 0.f, 1.f } );

		StructuralCell c{};
		c.localPosCm[0] = localCenterCm.x;
		c.localPosCm[1] = localCenterCm.y;
		c.localPosCm[2] = localCenterCm.z;
		c.halfExtCm[0] = half.x;
		c.halfExtCm[1] = half.y;
		c.halfExtCm[2] = half.z;
		c.grainAxis[0] = g.x;
		c.grainAxis[1] = g.y;
		c.grainAxis[2] = g.z;
		c.massKg = std::max( 0.05f, volM3 * props.densityKgM3 );
		c.material = mat;
		c.shelterOcclusionBits = shelterBits;
		c.flags = cell_flags::kIntact | ( anchored ? cell_flags::kAnchored : 0u ) |
				  ( loadBearing ? cell_flags::kLoadBearing : 0u );
		c.weibullSeed = seed ^ ( cellCount * 2654435761u );

		const uint32_t idx = cellCount++;
		cells[idx] = c;
		graphValid = false;
		intactCellMask.set( idx );
		if ( anchored )
			anchoredMask.set( idx );
		localMinCm = simd_min( localMinCm, localCenterCm - half );
		localMaxCm = simd_max( localMaxCm, localCenterCm + half );
		// Track approximate projected shelter/wind blocking area (largest face)
		const float ax = ( fullSizeCm.y * 0.01f ) * ( fullSizeCm.z * 0.01f );
		const float ay = ( fullSizeCm.x * 0.01f ) * ( fullSizeCm.z * 0.01f );
		const float az = ( fullSizeCm.x * 0.01f ) * ( fullSizeCm.y * 0.01f );
		totalInitialShelterAreaM2 += std::max( { ax, ay, az } );
		return true;
	}

	void clearGraphState() noexcept {
		bondCount = 0u;
		adjCount = 0u;
		graphValid = false;
		intactBondMask.reset();
		damagedBondMask.reset();
		for ( uint32_t c = 0u; c < cellCount; ++c ) {
			cells[c].firstAdj = 0u;
			cells[c].adjCount = 0u;
			liveAdjMask[c].reset();
		}
	}

	[[nodiscard]] bool isGraphValid() const noexcept { return graphValid; }

	// Automatically discover coincident face contacts & build CSR adjacency + static gravity clamping!
	bool finalizeGraph( float contactToleranceCm = 1.25f, bool tagGlassSpiderweb = false ) noexcept {
		clearGraphState();

		for ( uint32_t i = 0; i < cellCount; ++i ) {
			const auto& a = cells[i];
			const V3 aMin = a.posCm() - a.halfCm();
			const V3 aMax = a.posCm() + a.halfCm();

			for ( uint32_t j = i + 1; j < cellCount; ++j ) {
				const auto& b = cells[j];
				const V3 bMin = b.posCm() - b.halfCm();
				const V3 bMax = b.posCm() + b.halfCm();

				const V3 lo = simd_max( aMin, bMin );
				const V3 hi = simd_min( aMax, bMax );
				const V3 ext = hi - lo;

				// Check for touching face: one axis within tolerance, other two positive overlap
				int contactAxis = -1;
				for ( int axis = 0; axis < 3; ++axis ) {
					if ( ext[axis] >= -contactToleranceCm && ext[axis] <= contactToleranceCm ) {
						const float w1 = ext[( axis + 1 ) % 3];
						const float w2 = ext[( axis + 2 ) % 3];
						if ( w1 > 0.5f && w2 > 0.5f ) {
							contactAxis = axis;
							break;
						}
					}
				}
				if ( contactAxis < 0 )
					continue;
				if ( bondCount >= kMaxStructuralBonds ) {
					clearGraphState();
					return false;
				}

				const float w1M = ext[( contactAxis + 1 ) % 3] * 0.01f;
				const float w2M = ext[( contactAxis + 2 ) % 3] * 0.01f;
				const float areaM2 = w1M * w2M;
				// Section modulus S = b * h^2 / 6 using minimum bending depth for conservative cantilever check
				const float minDimM = std::min( w1M, w2M );
				const float maxDimM = std::max( w1M, w2M );
				const float sectionModulusM3 = ( maxDimM * minDimM * minDimM ) / 6.0f;

				V3 normal{};
				normal[contactAxis] = ( b.localPosCm[contactAxis] >= a.localPosCm[contactAxis] ) ? 1.f : -1.f;
				const V3 centroid = ( lo + hi ) * 0.5f;

				// Interface governed by the weaker (lower Griffith G_c) material of the pair
				const auto pa = materialProps( a.material );
				const auto pb = materialProps( b.material );
				const StructuralMaterialKind ifaceMat =
					( pa.griffithGcJm2 <= pb.griffithGcJm2 ) ? a.material : b.material;
				const auto pm = materialProps( ifaceMat );

				// Orthotropic grain alignment (average alignment against bond normal)
				const float ga = std::fabs( simd_dot( normal, a.grain() ) );
				const float gb = std::fabs( simd_dot( normal, b.grain() ) );
				const float grainAlign = 0.5f * ( ga + gb );

				const float effectiveGc = pm.griffithGcJm2 + ( pm.griffithCrossGrainGcJm2 - pm.griffithGcJm2 ) *
																 ( grainAlign * grainAlign );
				const float weibull = detail::weibullStrengthMultiplier( seed, bondCount, pm.weibullModulus );

				const uint8_t normCode = uint8_t(
					contactAxis * 2 + ( b.localPosCm[contactAxis] >= a.localPosCm[contactAxis] ? 0 : 1 ) );
				const float charDimA =
					std::max( 0.04f, ( a.halfExtCm[0] + a.halfExtCm[1] + a.halfExtCm[2] ) * 0.00667f );
				const float charDimB =
					std::max( 0.04f, ( b.halfExtCm[0] + b.halfExtCm[1] + b.halfExtCm[2] ) * 0.00667f );
				const float charDimBond = std::min( charDimA, charDimB );
				const float pulseSec =
					std::clamp( ( 2.5f * charDimBond ) / pm.waveSpeedMps * 18.f, 0.0022f, 0.0065f );
				const float safeArea = std::max( 1.e-5f, areaM2 );
				const float safeSecMod = std::max( 1.e-7f, sectionModulusM3 );
				const float gSq = grainAlign * grainAlign;

				StructuralBond bond{};
				bond.centroidCm[0] = centroid.x;
				bond.centroidCm[1] = centroid.y;
				bond.centroidCm[2] = centroid.z;
				bond.areaM2 = areaM2;
				bond.invPulseArea = 1.f / ( pulseSec * safeArea );
				bond.invPulseSecMod = 1.f / ( pulseSec * safeSecMod );
				bond.invSectionModulusM3 = 1.f / safeSecMod;
				bond.strengthScale = weibull;
				bond.fractureWorkJ = std::max( 0.25f, effectiveGc * areaM2 * ( 0.75f + 0.25f * weibull ) );
				bond.baseTensilePa =
					( pm.tensileStrengthMPa + ( pm.tensileParallelMPa - pm.tensileStrengthMPa ) * gSq ) *
					1.e6f * weibull;
				bond.baseCompPa = pm.compressiveStrengthMPa * 1.e6f * weibull;
				bond.baseShearPa = pm.shearStrengthMPa * 1.e6f * weibull;
				bond.cellA = uint8_t( i );
				bond.cellB = uint8_t( j );
				bond.interfaceMat = ifaceMat;
				bond.flags = bond_flags::kIntact | uint8_t( normCode << 4 );
				if ( tagGlassSpiderweb && ifaceMat == StructuralMaterialKind::LeadedGlass ) {
					// Alternate horizontal/vertical pane joints as radial vs concentric fracture lines
					bond.flags |=
						( contactAxis == 0 ) ? bond_flags::kRadialGlass : bond_flags::kConcentricGlass;
				}
				bonds[bondCount++] = bond;
			}
		}

		// Sync bitsets & build flat CSR adjacency list (O(V + E), zero heap allocations!)
		anchoredMask.reset();
		intactCellMask.reset();
		intactBondMask.reset();
		damagedBondMask.reset();
		for ( uint32_t c = 0; c < cellCount; ++c ) {
			liveAdjMask[c].reset();
			if ( cells[c].intact() )
				intactCellMask.set( c );
			if ( cells[c].anchored() )
				anchoredMask.set( c );
		}
		std::array<uint16_t, kMaxStructuralCells> deg{};
		for ( uint32_t b = 0; b < bondCount; ++b ) {
			++deg[bonds[b].cellA];
			++deg[bonds[b].cellB];
		}
		uint32_t cursor = 0;
		for ( uint32_t c = 0; c < cellCount; ++c ) {
			cells[c].firstAdj = cursor;
			cells[c].adjCount = deg[c];
			cursor += deg[c];
		}
		adjCount = cursor;
		if ( adjCount > kMaxStructuralAdj ) {
			clearGraphState();
			return false;
		}
		std::array<uint32_t, kMaxStructuralCells> writePos{};
		for ( uint32_t c = 0; c < cellCount; ++c )
			writePos[c] = cells[c].firstAdj;
		for ( uint32_t b = 0; b < bondCount; ++b ) {
			const uint16_t a = bonds[b].cellA;
			const uint16_t d = bonds[b].cellB;
			adj[writePos[a]++] = { uint16_t( b ), d };
			adj[writePos[d]++] = { uint16_t( b ), a };
			if ( bonds[b].intact() ) {
				intactBondMask.set( b );
				liveAdjMask[a].set( d );
				liveAdjMask[d].set( a );
			}
			if ( bonds[b].damage > 0.f ) {
				damagedBondMask.set( b );
			}
		}

		// Precompute static gravity normal clamping on horizontal masonry bed joints!
		for ( uint32_t b = 0; b < bondCount; ++b ) {
			auto& bond = bonds[b];
			if ( ( bond.normalCode() >> 1 ) == 2u && bond.areaM2 > 1.e-5f ) {
				float aboveMassKg = 0.f;
				const float zPlane = bond.centroidCm[2];
				for ( uint32_t c = 0; c < cellCount; ++c ) {
					if ( cells[c].localPosCm[2] > zPlane &&
						 std::fabs( cells[c].localPosCm[0] - bond.centroidCm[0] ) <=
							 cells[c].halfExtCm[0] + 35.f &&
						 std::fabs( cells[c].localPosCm[1] - bond.centroidCm[1] ) <=
							 cells[c].halfExtCm[1] + 35.f ) {
						aboveMassKg += cells[c].massKg;
					}
				}
				bond.normalCompressionPa = ( aboveMassKg * physics::rigid::gravityMps2 ) / bond.areaM2;
			}
		}

		// Populate precomputed Wave-2 hot tables (AoSoA-4 AABBs, cantilever cells, Steiner moments, BondHot)
		const uint32_t cellQuads = ( cellCount + 3u ) >> 2;
		for ( uint32_t q = 0; q < cellQuads; ++q ) {
			auto& aq = cellAabbQuads[q];
			for ( uint32_t lane = 0; lane < 4u; ++lane ) {
				const uint32_t ci = ( q << 2 ) + lane;
				if ( ci < cellCount ) {
					const auto& c = cells[ci];
					aq.minX[lane] = c.localPosCm[0] - c.halfExtCm[0];
					aq.maxX[lane] = c.localPosCm[0] + c.halfExtCm[0];
					aq.minY[lane] = c.localPosCm[1] - c.halfExtCm[1];
					aq.maxY[lane] = c.localPosCm[1] + c.halfExtCm[1];
					aq.minZ[lane] = c.localPosCm[2] - c.halfExtCm[2];
					aq.maxZ[lane] = c.localPosCm[2] + c.halfExtCm[2];
				} else {
					aq.minX[lane] = 1.e9f;
					aq.maxX[lane] = 1.e9f;
					aq.minY[lane] = 1.e9f;
					aq.maxY[lane] = 1.e9f;
					aq.minZ[lane] = 1.e9f;
					aq.maxZ[lane] = 1.e9f;
				}
			}
		}

		for ( uint32_t c = 0; c < cellCount; ++c ) {
			const auto& sc = cells[c];
			cellCant[c] = { sc.massKg,
							sc.massKg * sc.localPosCm[0],
							sc.massKg * sc.localPosCm[1],
							sc.localPosCm[0],
							sc.localPosCm[1],
							sc.firstAdj,
							sc.adjCount,
							0u };

			const double m = double( sc.massKg );
			const double xCm = double( sc.localPosCm[0] );
			const double yCm = double( sc.localPosCm[1] );
			const double zCm = double( sc.localPosCm[2] );
			const double xM = xCm * 0.01;
			const double yM = yCm * 0.01;
			const double zM = zCm * 0.01;
			const double sx = double( sc.halfExtCm[0] ) * 0.02;
			const double sy = double( sc.halfExtCm[1] ) * 0.02;
			const double sz = double( sc.halfExtCm[2] ) * 0.02;
			const double sI00 = m * ( sy * sy + sz * sz ) / 12.0;
			const double sI11 = m * ( sx * sx + sz * sz ) / 12.0;
			const double sI22 = m * ( sx * sx + sy * sy ) / 12.0;
			cellMoments[c] = {
				m,
				m * xCm,
				m * yCm,
				m * zCm,
				sI00 + m * ( yM * yM + zM * zM ),
				sI11 + m * ( xM * xM + zM * zM ),
				sI22 + m * ( xM * xM + yM * yM ),
				m * xM * yM,
				m * xM * zM,
				m * yM * zM,
				sI00,
				sI11,
				sI22,
				sI00 > 1.e-12 ? ( 1.0 / sI00 ) : 0.0,
				sI11 > 1.e-12 ? ( 1.0 / sI11 ) : 0.0,
				sI22 > 1.e-12 ? ( 1.0 / sI22 ) : 0.0,
			};
		}

		for ( uint32_t b = 0; b < bondCount; ++b ) {
			const auto& bond = bonds[b];
			const auto bm = materialProps( bond.interfaceMat );
			const float invBaseTensile = 1.f / std::max( 1.e3f, bond.baseTensilePa );
			const float invBaseComp = 1.f / std::max( 1.e3f, bond.baseCompPa );
			const float fricScale = bm.mohrCoulombFriction * bond.strengthScale;
			const float baseClampedShear =
				std::max( 1.e3f, bond.baseShearPa + fricScale * bond.normalCompressionPa );
			const float invBaseClampedShear = 1.f / baseClampedShear;
			const float invShearPulse = bond.invPulseArea * invBaseClampedShear;
			const float invBendTens = bond.invPulseSecMod * invBaseTensile;
			const float baseCapTensile =
				std::max( 1.e3f, 0.75f * ( bm.tensileStrengthMPa * 1.e6f * bond.strengthScale ) +
									 0.25f * bond.baseTensilePa );
			const float bCoeff = ( physics::rigid::gravityMps2 * bond.invSectionModulusM3 ) / baseCapTensile;
			const float sCoeff = ( physics::rigid::gravityMps2 / std::max( 1.e-5f, bond.areaM2 ) ) /
								 std::max( 1.e3f, bond.baseShearPa );
			const float boostSq = ( bond.interfaceMat == StructuralMaterialKind::LeadedGlass )
									  ? ( ( bond.flags & bond_flags::kRadialGlass ) ? 4.41f : 3.0625f )
									  : 1.0f;
			const float cutShearSq = ( bond.interfaceMat == StructuralMaterialKind::Timber ||
									   bond.interfaceMat == StructuralMaterialKind::PlasterCeramic ||
									   bond.interfaceMat == StructuralMaterialKind::LeadedGlass )
										 ? ( 1.85f * 1.85f )
										 : ( 0.65f * 0.65f );

			BondHot bh{};
			bh.centroidCm[0] = bond.centroidCm[0];
			bh.centroidCm[1] = bond.centroidCm[1];
			bh.centroidCm[2] = bond.centroidCm[2];
			bh.areaM2 = bond.areaM2;
			bh.fractureWorkJ = bond.fractureWorkJ;
			bh.invAxialTensile = bond.invPulseArea * invBaseTensile;
			bh.invAxialComp = bond.invPulseArea * invBaseComp;
			bh.shearDenomBase = baseClampedShear / bond.invPulseArea;
			bh.invShearDenomBaseSq = invShearPulse * invShearPulse;
			bh.invBendTensileSq = invBendTens * invBendTens;
			bh.frictionScale = fricScale;
			bh.cantBendCoeffSq = bCoeff * bCoeff;
			bh.cantShearCoeffSq = sCoeff * sCoeff;
			bh.boostScaleSq = boostSq;
			bh.cutShearMultSq = cutShearSq;
			bh.cellA = bond.cellA;
			bh.cellB = bond.cellB;
			bh.flags = bond.flags;
			bh.interfaceMat = bond.interfaceMat;
			bondsHot[b] = bh;
		}
		graphValid = true;
		return true;
	}

	uint32_t intactCellCount() const noexcept { return intactCellMask.popcount(); }

	uint32_t intactBondCount() const noexcept { return intactBondMask.popcount(); }

	bool nearLocalPoint( V3 localPosCm, float marginCm ) const noexcept {
		return localPosCm.x >= localMinCm.x - marginCm && localPosCm.x <= localMaxCm.x + marginCm &&
			   localPosCm.y >= localMinCm.y - marginCm && localPosCm.y <= localMaxCm.y + marginCm &&
			   localPosCm.z >= localMinCm.z - marginCm && localPosCm.z <= localMaxCm.z + marginCm;
	}

	// ========================================================================
	// Core Microsecond Impact Wavefront + Cantilever Collapse Solver (0 Allocs!)
	// ========================================================================
	fx::Result<fx::Unit, DestructionError>
	applyImpactInto( const StructuralImpact& impact, FractureResult& out,
					 const DestructionStyle& style = DestructionStyle::realismDefault(),
					 const DebrisLodBudget& budget = {} ) noexcept {
		DirectAdapter ad{ *this };
		return detail::solveImpactCore( ad, impact, out, style, budget );
	}

	fx::Result<FractureResult, DestructionError>
	applyImpact( const StructuralImpact& impact,
				 const DestructionStyle& style = DestructionStyle::realismDefault(),
				 const DebrisLodBudget& budget = {} ) noexcept {
		FractureResult out{};
		auto r = applyImpactInto( impact, out, style, budget );
		if ( !r )
			return fx::Result<FractureResult, DestructionError>::failure( r.error() );
		return fx::Result<FractureResult, DestructionError>::success( std::move( out ) );
	}

	// Query whether the current undamaged/damaged structure is in static gravitational equilibrium.
	// Useful for unit tests verifying undamaged arches/galleries have 0 spontaneous cantilever failures!
	uint32_t checkStaticEquilibrium( float dramaScale = 1.0f ) noexcept {
		DirectAdapter ad{ *this };
		uint16_t broken = 0;
		uint16_t yielded = 0;
		uint16_t cantilever = 0;
		float area = 0.f;
		V3 wc{};
		float ws = 0.f;
		(void)detail::solveCantileverCore( ad, dramaScale, broken, yielded, cantilever, area, wc, ws );
		return cantilever;
	}

private:
	struct DirectAdapter {
		DestructibleStructure& s;

		uint32_t id() const noexcept { return s.id; }
		uint32_t cellCount() const noexcept { return s.cellCount; }
		V3 toLocalPoint( V3 w ) const noexcept { return s.toLocalPoint( w ); }
		V3 toWorldPoint( V3 l ) const noexcept { return s.toWorldPoint( l ); }
		V3 toLocalDir( V3 w ) const noexcept { return s.toLocalDir( w ); }
		V3 toWorldDir( V3 l ) const noexcept { return s.toWorldDir( l ); }
		Bitset128 intactCells() const noexcept { return s.intactCellMask; }
		const Bitset384& intactBonds() const noexcept { return s.intactBondMask; }
		Bitset128 anchoredMask() const noexcept { return s.anchoredMask; }
		const Bitset128* liveAdj() const noexcept { return s.liveAdjMask.data(); }
		const StructuralCell& cell( uint32_t i ) const noexcept { return s.cells[i]; }
		const StructuralBond& bond( uint32_t b ) const noexcept { return s.bonds[b]; }
		const BondHot& bondHot( uint32_t b ) const noexcept { return s.bondsHot[b]; }
		const CellCantPrecomp& cellCant( uint32_t i ) const noexcept { return s.cellCant[i]; }
		const CellMomentPrecomp& cellMoment( uint32_t i ) const noexcept { return s.cellMoments[i]; }
		const CellAabbQuad4* cellAabbQuads() const noexcept { return s.cellAabbQuads.data(); }
		const AdjEntry& adjEntry( uint32_t ai ) const noexcept { return s.adj[ai]; }
		bool hasAnyDamagedBonds() const noexcept { return s.damagedBondMask.anyOverlap( s.intactBondMask ); }
		float bondDamageVal( uint32_t b ) const noexcept {
			return s.damagedBondMask.test( b ) ? s.bonds[b].damage : 0.f;
		}
		void setBondDamage( uint32_t b, float v ) noexcept {
			s.bonds[b].damage = v;
			if ( v > 0.f )
				s.damagedBondMask.set( b );
			else
				s.damagedBondMask.clear( b );
		}
		float bondPlasticVal( uint32_t b ) const noexcept { return s.bonds[b].plasticStrain; }
		void setBondPlastic( uint32_t b, float v ) noexcept { s.bonds[b].plasticStrain = v; }
		void markBondYielded( uint32_t b ) noexcept { s.bonds[b].flags |= bond_flags::kYielded; }
		void addCellPlasticBend( uint32_t c, float delta ) noexcept { s.cells[c].plasticBendRad += delta; }
		void breakBond( uint32_t b ) noexcept {
			auto& bond = s.bonds[b];
			bond.damage = 1.f;
			bond.flags &= ~bond_flags::kIntact;
			s.damagedBondMask.set( b );
			s.intactBondMask.clear( b );
			s.liveAdjMask[bond.cellA].clear( bond.cellB );
			s.liveAdjMask[bond.cellB].clear( bond.cellA );
		}
		void markCellSpalled( uint32_t c ) noexcept { s.cells[c].flags |= cell_flags::kSpalled; }
		void addCellFatigue( uint32_t c, float delta ) noexcept {
			s.cells[c].fatigue = std::min( 1.f, s.cells[c].fatigue + delta );
		}
		void detachCell( uint32_t c ) noexcept {
			s.cells[c].flags &= ~cell_flags::kIntact;
			s.intactCellMask.clear( c );
		}
		uint32_t allocIslandSerial() noexcept { return s.nextIslandSerial++; }
		void setCellIsland( uint32_t c, uint16_t island ) noexcept { s.cells[c].islandId = island; }
		float& currentBreachAreaM2() noexcept { return s.currentBreachAreaM2; }
		float totalInitialShelterAreaM2() const noexcept { return s.totalInitialShelterAreaM2; }
	};
};

// ============================================================================
// Decima Resource / Instance Split (Wave 2)
//   - StructuralTopologyResource: immutable shared geometry, bonds, CSR & masks
//   - StructuralInstanceState: compact mutable state (< 1 KiB active set for
//     a 13-cell archway; ~58x smaller reset than copying DestructibleStructure!)
// ============================================================================
struct StructuralTopologyResource {
	uint32_t seed = 1;
	V3 localMinCm{ 1.e9f, 1.e9f, 1.e9f };
	V3 localMaxCm{ -1.e9f, -1.e9f, -1.e9f };
	float totalInitialShelterAreaM2 = 0.f;
	uint32_t cellCount = 0;
	uint32_t bondCount = 0;
	uint32_t adjCount = 0;

	Bitset128 anchoredMask{};
	Bitset128 initialIntactCells{};
	Bitset384 initialIntactBonds{};
	std::array<Bitset128, kMaxStructuralCells> initialLiveAdj{};

	std::array<StructuralCell, kMaxStructuralCells> cells{};
	std::array<StructuralBond, kMaxStructuralBonds> bonds{};
	std::array<AdjEntry, kMaxStructuralAdj> adj{};
	std::array<CellAabbQuad4, kMaxStructuralCells / 4> cellAabbQuads{};
	std::array<CellCantPrecomp, kMaxStructuralCells> cellCant{};
	std::array<CellMomentPrecomp, kMaxStructuralCells> cellMoments{};
	std::array<BondHot, kMaxStructuralBonds> bondsHot{};

	static StructuralTopologyResource fromStructure( const DestructibleStructure& s ) noexcept {
		StructuralTopologyResource topo{};
		topo.seed = s.seed;
		topo.localMinCm = s.localMinCm;
		topo.localMaxCm = s.localMaxCm;
		topo.totalInitialShelterAreaM2 = s.totalInitialShelterAreaM2;
		topo.cellCount = s.cellCount;
		topo.bondCount = s.bondCount;
		topo.adjCount = s.adjCount;
		topo.anchoredMask = s.anchoredMask;
		topo.initialIntactCells = s.intactCellMask;
		topo.initialIntactBonds = s.intactBondMask;
		if ( s.cellCount > 0u ) {
			std::memcpy( topo.initialLiveAdj.data(), s.liveAdjMask.data(),
						 size_t( s.cellCount ) * sizeof( Bitset128 ) );
			std::memcpy( topo.cells.data(), s.cells.data(), size_t( s.cellCount ) * sizeof( StructuralCell ) );
			const uint32_t cellQuads = ( s.cellCount + 3u ) >> 2;
			std::memcpy( topo.cellAabbQuads.data(), s.cellAabbQuads.data(),
						 size_t( cellQuads ) * sizeof( CellAabbQuad4 ) );
			std::memcpy( topo.cellCant.data(), s.cellCant.data(),
						 size_t( s.cellCount ) * sizeof( CellCantPrecomp ) );
			std::memcpy( topo.cellMoments.data(), s.cellMoments.data(),
						 size_t( s.cellCount ) * sizeof( CellMomentPrecomp ) );
		}
		if ( s.bondCount > 0u ) {
			std::memcpy( topo.bonds.data(), s.bonds.data(), size_t( s.bondCount ) * sizeof( StructuralBond ) );
			std::memcpy( topo.bondsHot.data(), s.bondsHot.data(), size_t( s.bondCount ) * sizeof( BondHot ) );
		}
		if ( s.adjCount > 0u ) {
			std::memcpy( topo.adj.data(), s.adj.data(), size_t( s.adjCount ) * sizeof( AdjEntry ) );
		}
		return topo;
	}
};

struct alignas( 128 ) StructuralInstanceState {
	// Cache Line 0 (0..127 B): metadata + hot active state bitsets
	const StructuralTopologyResource* topology = nullptr;
	uint32_t id = 0;
	float yawRad = 0.f;
	V3 worldOriginCm{};
	float cosYaw = 1.f;
	float sinYaw = 0.f;
	float currentBreachAreaM2 = 0.f;
	uint32_t nextIslandSerial = 1;
	uint16_t cellCount = 0;
	uint16_t bondCount = 0;
	Bitset128 intactCellMask{};
	Bitset384 intactBondMask{};

	// Cache Line 1+ (128..447 B): dirty masks + cellIslandId[0..31] packed in Line 1!
	Bitset128 dirtyAdjCells{};
	Bitset384 damagedBondMask{};
	std::array<uint16_t, kMaxStructuralCells> cellIslandId{};

	// Secondary rare bitsets (448..495 B)
	Bitset128 spalledCellMask{};
	Bitset128 fatiguedCellMask{};
	Bitset128 plasticCellMask{};

	// Cache-line-aligned live adjacency & bond damage (512..4095 B)
	alignas( 128 ) std::array<Bitset128, kMaxStructuralCells> liveAdjMask{};
	std::array<float, kMaxStructuralBonds> bondDamage{};

	// Cold ductile/fatigue arrays (never touched on brittle clean fracture!)
	Bitset384 yieldedBondMask{};
	std::array<float, kMaxStructuralBonds> bondPlasticStrain{};
	std::array<float, kMaxStructuralCells> cellFatigue{};
	std::array<float, kMaxStructuralCells> cellPlasticBendRad{};

	void setPose( V3 originCm, float yawRadians = 0.f ) noexcept {
		worldOriginCm = originCm;
		yawRad = yawRadians;
		cosYaw = std::cos( yawRadians );
		sinYaw = std::sin( yawRadians );
	}

	V3 toLocalPoint( V3 worldCm ) const noexcept {
		const V3 rel = worldCm - worldOriginCm;
		return ( sinYaw == 0.f && cosYaw == 1.f ) ? rel : detail::unrotateYawZ( rel, cosYaw, sinYaw );
	}
	V3 toWorldPoint( V3 localCm ) const noexcept {
		if ( sinYaw == 0.f && cosYaw == 1.f )
			return worldOriginCm + localCm;
		return worldOriginCm + detail::rotateYawZ( localCm, cosYaw, sinYaw );
	}
	V3 toLocalDir( V3 worldDir ) const noexcept {
		return ( sinYaw == 0.f && cosYaw == 1.f ) ? worldDir : detail::unrotateYawZ( worldDir, cosYaw, sinYaw );
	}
	V3 toWorldDir( V3 localDir ) const noexcept {
		return ( sinYaw == 0.f && cosYaw == 1.f ) ? localDir : detail::rotateYawZ( localDir, cosYaw, sinYaw );
	}

	bool nearLocalPoint( V3 localPosCm, float marginCm ) const noexcept {
		if ( !topology )
			return false;
		return localPosCm.x >= topology->localMinCm.x - marginCm &&
			   localPosCm.x <= topology->localMaxCm.x + marginCm &&
			   localPosCm.y >= topology->localMinCm.y - marginCm &&
			   localPosCm.y <= topology->localMaxCm.y + marginCm &&
			   localPosCm.z >= topology->localMinCm.z - marginCm &&
			   localPosCm.z <= topology->localMaxCm.z + marginCm;
	}

	// Dirty-mask O(k_dirty) reset when reusing the same topology; bounded full reset on first bind!
	void resetFromTopology( const StructuralTopologyResource& topo ) noexcept {
		currentBreachAreaM2 = 0.f;
		nextIslandSerial = 1;
		if ( topology == &topo ) {
			Bitset128 detached = topo.initialIntactCells & ( ~intactCellMask );
			while ( detached.any() )
				cellIslandId[detached.popLsb()] = 0u;
			intactCellMask = topo.initialIntactCells;
			intactBondMask = topo.initialIntactBonds;
			spalledCellMask.reset();
			while ( dirtyAdjCells.any() ) {
				const uint32_t c = dirtyAdjCells.popLsb();
				liveAdjMask[c] = topo.initialLiveAdj[c];
			}
			if ( damagedBondMask.any() ) {
				while ( damagedBondMask.any() )
					bondDamage[damagedBondMask.popLsb()] = 0.f;
			}
			if ( yieldedBondMask.any() ) {
				while ( yieldedBondMask.any() )
					bondPlasticStrain[yieldedBondMask.popLsb()] = 0.f;
			}
			if ( fatiguedCellMask.any() ) {
				while ( fatiguedCellMask.any() )
					cellFatigue[fatiguedCellMask.popLsb()] = 0.f;
			}
			if ( plasticCellMask.any() ) {
				while ( plasticCellMask.any() )
					cellPlasticBendRad[plasticCellMask.popLsb()] = 0.f;
			}
			return;
		}
		topology = &topo;
		cellCount = uint16_t( topo.cellCount );
		bondCount = uint16_t( topo.bondCount );
		intactCellMask = topo.initialIntactCells;
		spalledCellMask.reset();
		intactBondMask = topo.initialIntactBonds;
		yieldedBondMask.reset();
		dirtyAdjCells.reset();
		damagedBondMask.reset();
		fatiguedCellMask.reset();
		plasticCellMask.reset();
		if ( cellCount > 0u ) {
			std::memcpy( liveAdjMask.data(), topo.initialLiveAdj.data(),
						 size_t( cellCount ) * sizeof( Bitset128 ) );
			std::memset( cellFatigue.data(), 0, size_t( cellCount ) * sizeof( float ) );
			std::memset( cellPlasticBendRad.data(), 0, size_t( cellCount ) * sizeof( float ) );
			std::memset( cellIslandId.data(), 0, size_t( cellCount ) * sizeof( uint16_t ) );
		}
		if ( bondCount > 0u ) {
			std::memset( bondDamage.data(), 0, size_t( bondCount ) * sizeof( float ) );
			std::memset( bondPlasticStrain.data(), 0, size_t( bondCount ) * sizeof( float ) );
		}
	}

	void bindFromStructure( const StructuralTopologyResource& topo,
							const DestructibleStructure& src ) noexcept {
		id = src.id;
		worldOriginCm = src.worldOriginCm;
		yawRad = src.yawRad;
		cosYaw = src.cosYaw;
		sinYaw = src.sinYaw;
		resetFromTopology( topo );
	}

	uint32_t intactCellCount() const noexcept { return intactCellMask.popcount(); }
	uint32_t intactBondCount() const noexcept { return intactBondMask.popcount(); }

	// Active working-set size touched by resetFromTopology() for this topology.
	size_t activeWorkingSetBytes() const noexcept {
		return sizeof( intactCellMask ) + sizeof( spalledCellMask ) + sizeof( intactBondMask ) +
			   sizeof( yieldedBondMask ) + sizeof( dirtyAdjCells ) + sizeof( damagedBondMask ) +
			   sizeof( fatiguedCellMask ) + sizeof( plasticCellMask ) +
			   size_t( cellCount ) * ( sizeof( Bitset128 ) + 2 * sizeof( float ) + sizeof( uint16_t ) ) +
			   size_t( bondCount ) * ( 2 * sizeof( float ) );
	}

	fx::Result<fx::Unit, DestructionError>
	applyImpactInto( const StructuralImpact& impact, FractureResult& out,
					 const DestructionStyle& style = DestructionStyle::realismDefault(),
					 const DebrisLodBudget& budget = {} ) noexcept {
		if ( !topology )
			return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::StructureNotFound );
		SplitAdapter ad{ *topology, *this };
		return detail::solveImpactCore( ad, impact, out, style, budget );
	}

	fx::Result<FractureResult, DestructionError>
	applyImpact( const StructuralImpact& impact,
				 const DestructionStyle& style = DestructionStyle::realismDefault(),
				 const DebrisLodBudget& budget = {} ) noexcept {
		FractureResult out{};
		auto r = applyImpactInto( impact, out, style, budget );
		if ( !r )
			return fx::Result<FractureResult, DestructionError>::failure( r.error() );
		return fx::Result<FractureResult, DestructionError>::success( std::move( out ) );
	}

	uint32_t checkStaticEquilibrium( float dramaScale = 1.0f ) noexcept {
		if ( !topology )
			return 0u;
		SplitAdapter ad{ *topology, *this };
		uint16_t broken = 0;
		uint16_t yielded = 0;
		uint16_t cantilever = 0;
		float area = 0.f;
		V3 wc{};
		float ws = 0.f;
		(void)detail::solveCantileverCore( ad, dramaScale, broken, yielded, cantilever, area, wc, ws );
		return cantilever;
	}

private:
	struct SplitAdapter {
		const StructuralTopologyResource& topo;
		StructuralInstanceState& st;

		uint32_t id() const noexcept { return st.id; }
		uint32_t cellCount() const noexcept { return st.cellCount; }
		V3 toLocalPoint( V3 w ) const noexcept { return st.toLocalPoint( w ); }
		V3 toWorldPoint( V3 l ) const noexcept { return st.toWorldPoint( l ); }
		V3 toLocalDir( V3 w ) const noexcept { return st.toLocalDir( w ); }
		V3 toWorldDir( V3 l ) const noexcept { return st.toWorldDir( l ); }
		Bitset128 intactCells() const noexcept { return st.intactCellMask; }
		const Bitset384& intactBonds() const noexcept { return st.intactBondMask; }
		Bitset128 anchoredMask() const noexcept { return topo.anchoredMask; }
		const Bitset128* liveAdj() const noexcept { return st.liveAdjMask.data(); }
		const StructuralCell& cell( uint32_t i ) const noexcept { return topo.cells[i]; }
		const StructuralBond& bond( uint32_t b ) const noexcept { return topo.bonds[b]; }
		const BondHot& bondHot( uint32_t b ) const noexcept { return topo.bondsHot[b]; }
		const CellCantPrecomp& cellCant( uint32_t i ) const noexcept { return topo.cellCant[i]; }
		const CellMomentPrecomp& cellMoment( uint32_t i ) const noexcept { return topo.cellMoments[i]; }
		const CellAabbQuad4* cellAabbQuads() const noexcept { return topo.cellAabbQuads.data(); }
		const AdjEntry& adjEntry( uint32_t ai ) const noexcept { return topo.adj[ai]; }
		bool hasAnyDamagedBonds() const noexcept { return st.damagedBondMask.anyOverlap( st.intactBondMask ); }
		float bondDamageVal( uint32_t b ) const noexcept {
			return st.damagedBondMask.test( b ) ? st.bondDamage[b] : 0.f;
		}
		void setBondDamage( uint32_t b, float v ) noexcept {
			st.bondDamage[b] = v;
			st.damagedBondMask.set( b );
		}
		float bondPlasticVal( uint32_t b ) const noexcept {
			return st.yieldedBondMask.test( b ) ? st.bondPlasticStrain[b] : 0.f;
		}
		void setBondPlastic( uint32_t b, float v ) noexcept {
			st.bondPlasticStrain[b] = v;
			st.yieldedBondMask.set( b );
		}
		void markBondYielded( uint32_t b ) noexcept { st.yieldedBondMask.set( b ); }
		void addCellPlasticBend( uint32_t c, float delta ) noexcept {
			st.cellPlasticBendRad[c] += delta;
			st.plasticCellMask.set( c );
		}
		void breakBond( uint32_t b ) noexcept {
			st.bondDamage[b] = 1.f;
			st.damagedBondMask.set( b );
			st.intactBondMask.clear( b );
			const auto& bh = topo.bondsHot[b];
			st.liveAdjMask[bh.cellA].clear( bh.cellB );
			st.liveAdjMask[bh.cellB].clear( bh.cellA );
			st.dirtyAdjCells.set( bh.cellA );
			st.dirtyAdjCells.set( bh.cellB );
		}
		void markCellSpalled( uint32_t c ) noexcept { st.spalledCellMask.set( c ); }
		void addCellFatigue( uint32_t c, float delta ) noexcept {
			st.cellFatigue[c] = std::min( 1.f, st.cellFatigue[c] + delta );
			st.fatiguedCellMask.set( c );
		}
		void detachCell( uint32_t c ) noexcept { st.intactCellMask.clear( c ); }
		uint32_t allocIslandSerial() noexcept { return st.nextIslandSerial++; }
		void setCellIsland( uint32_t c, uint16_t island ) noexcept { st.cellIslandId[c] = island; }
		float& currentBreachAreaM2() noexcept { return st.currentBreachAreaM2; }
		float totalInitialShelterAreaM2() const noexcept { return topo.totalInitialShelterAreaM2; }
	};
};

// ============================================================================
// Falling Debris -> Combatant Kinetic Impact Coupling!
// ============================================================================
inline combat::StrikeInput makeFallingDebrisStrike( const DebrisDetachedEvent& debris, float fallTimeSec,
													V3 targetPosCm,
													combat::HitZone zone = combat::HitZone::Head ) {
	const float dt = std::max( 0.f, fallTimeSec );
	const float g = engine::physics::rigid::gravityMps2 * std::max( 0.1f, debris.hangTimeGravityScale );
	const V3 impactVelMps{ debris.linearVelMps[0], debris.linearVelMps[1], debris.linearVelMps[2] - g * dt };
	const float speed = simd_length( impactVelMps );
	const V3 velDir = combat::safeNormalize( impactVelMps, V3{ 0.f, 0.f, -1.f } );

	// Kinetic energy = 0.5 * m * v^2 + 0.5 * sum(I_k * omega_k^2)
	const float linKe = 0.5f * debris.massKg * speed * speed;
	const float rotKe =
		0.5f * ( debris.inertiaDiagKgM2[0] * debris.angularVelRadS[0] * debris.angularVelRadS[0] +
				 debris.inertiaDiagKgM2[1] * debris.angularVelRadS[1] * debris.angularVelRadS[1] +
				 debris.inertiaDiagKgM2[2] * debris.angularVelRadS[2] * debris.angularVelRadS[2] );

	const auto mat = static_cast<StructuralMaterialKind>( debris.materialKind );
	const float faceAreaCm2 =
		std::max( 16.f, ( debris.halfExtCm[0] * 2.f ) * ( debris.halfExtCm[1] * 2.f ) * 0.35f );

	combat::StrikeInput strike{};
	strike.modality =
		( mat == StructuralMaterialKind::LeadedGlass ) ? combat::HitModality::Cut : combat::HitModality::Blunt;
	strike.hitZone = zone;
	strike.worldPosCm = targetPosCm;
	strike.impactNormal = -velDir; // Outward target normal opposing falling debris velocity
	strike.incomingVelMps = impactVelMps;
	strike.bladeEdgeDir = velDir;
	strike.contactDurationSec = ( mat == StructuralMaterialKind::Timber ) ? 0.008f : 0.005f;
	strike.contactAreaCm2 = faceAreaCm2;
	strike.explicitEnergyJ = std::max( 0.f, linKe + rotKe );
	strike.weapon = combat::WeaponProfile::fallingMasonry( debris.massKg, faceAreaCm2 * 100.f );
	strike.weapon.materialId = materialProps( mat ).physicsMaterialSlot;
	return strike;
}

inline fx::Result<combat::StrikeResolution, combat::CombatError> resolveFallingDebrisImpact(
	const DebrisDetachedEvent& debris, float fallTimeSec, V3 targetPosCm, combat::HitZone zone,
	const combat::GuardGeometryState& guard, const combat::ArmorTissueStack& armor,
	const combat::EnvironmentContactContext& env,
	const combat::StylizationProfile& combatStyle = combat::StylizationProfile::realismDefault(),
	float defenderMassKg = 62.f ) noexcept {
	const auto strike = makeFallingDebrisStrike( debris, fallTimeSec, targetPosCm, zone );
	return combat::resolveStrikeDirect( strike, guard, armor, env, combatStyle, defenderMassKg );
}

[[nodiscard]] inline auto resolveFallingDebrisEffect( engine::ecs::Entity target,
													  const DebrisDetachedEvent& debris, float fallTimeSec,
													  V3 targetPosCm,
													  combat::HitZone zone = combat::HitZone::Head ) {
	const auto strike = makeFallingDebrisStrike( debris, fallTimeSec, targetPosCm, zone );
	return combat::resolveStrikeEffect( target, strike );
}

// ============================================================================
// Pure Typed Effect Event Emission & Event-Driven 0 Hz DestructionWorld
// ============================================================================
using DestructionContract = tick::DomainContract<
	tick::Emits<StructureBreachedEvent, DebrisDetachedEvent, DestructionDustEvent, events::HtnAlertEvent>,
	tick::Consumes<events::CombatImpactEvent, events::RigidContactEvent>>;

inline void preRegisterDestructionEvents( events::EventBus& bus ) {
	bus.registerEvent<events::CombatImpactEvent>();
	bus.registerEvent<events::RigidContactEvent>();
	bus.registerEvent<StructureBreachedEvent>();
	bus.registerEvent<DebrisDetachedEvent>();
	bus.registerEvent<DestructionDustEvent>();
	bus.registerEvent<events::HtnAlertEvent>();
}

inline fx::Result<fx::Unit, DestructionError>
emitFractureEventsDirect( const FractureResult& res, const events::EventRuntime& rt ) noexcept {
	if ( res.breached ) {
		auto r = events::emit( res.breachEvent ).run( rt );
		if ( !r )
			return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::EventFault );
	}
	for ( uint16_t i = 0; i < res.detachedIslandCount; ++i ) {
		auto r = events::emit( res.detachedIslands[i] ).run( rt );
		if ( !r )
			return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::EventFault );
	}
	for ( uint16_t i = 0; i < res.dustEventCount; ++i ) {
		auto r = events::emit( res.dustEvents[i] ).run( rt );
		if ( !r )
			return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::EventFault );
	}
	if ( res.brokenBonds > 0 || res.detachedCells > 0 ) {
		events::HtnAlertEvent alert{};
		alert.alertPosCm[0] = res.breachEvent.breachCenterCm[0];
		alert.alertPosCm[1] = res.breachEvent.breachCenterCm[1];
		alert.alertPosCm[2] = res.breachEvent.breachCenterCm[2];
		alert.threatLevel =
			combat::clamp01( ( float( res.brokenBonds ) * 0.12f ) + ( float( res.detachedCells ) * 0.18f ) );
		alert.alertKind = 100u; // Structural fracture / collapse acoustic alert
		alert.groupId = 1u;
		auto r = events::emit( alert ).run( rt );
		if ( !r )
			return fx::Result<fx::Unit, DestructionError>::failure( DestructionError::EventFault );
	}
	return fx::Result<fx::Unit, DestructionError>::success( fx::Unit{} );
}

[[nodiscard]] inline auto emitFractureEventsEffect( const FractureResult& res ) {
	return fx::defer<const FractureResult*, DestructionError, events::EventRuntime>(
		[resPtr = &res]( const events::EventRuntime& rt )
			-> fx::Result<const FractureResult*, DestructionError> {
			auto emitted = emitFractureEventsDirect( *resPtr, rt );
			if ( !emitted )
				return fx::Result<const FractureResult*, DestructionError>::failure( emitted.error() );
			return fx::Result<const FractureResult*, DestructionError>::success( resPtr );
		} );
}
void emitFractureEventsEffect( FractureResult&& ) = delete;

// Heap-backed structure pool + reusable FractureResult scratch:
// sizeof(DestructionWorld) == 528 B (<= 4 KiB; permanently eliminates the 2.20 MiB stack bomb
// on 512 KiB macOS worker threads while staying 100% zero-allocation on the impact hot path!).
class DestructionWorld {
	std::array<std::unique_ptr<DestructibleStructure>, kMaxStructuresInWorld> items{};
	std::unique_ptr<FractureResult> scratch{};
	uint32_t count = 0;

public:
	DestructionWorld() noexcept = default;
	DestructionWorld( DestructionWorld&& ) noexcept = default;
	DestructionWorld& operator=( DestructionWorld&& ) noexcept = default;

	DestructionWorld( const DestructionWorld& other ) {
		for ( uint32_t i = 0; i < other.count; ++i ) {
			if ( other.items[i] )
				items[i] = std::make_unique<DestructibleStructure>( *other.items[i] );
		}
		if ( other.count > 0u )
			scratch = std::make_unique<FractureResult>();
		count = other.count;
	}

	DestructionWorld& operator=( const DestructionWorld& other ) {
		if ( this == &other )
			return *this;
		DestructionWorld tmp( other );
		*this = std::move( tmp );
		return *this;
	}

	uint32_t size() const noexcept { return count; }

	bool addStructure( const DestructibleStructure& s ) noexcept {
		if ( count >= kMaxStructuresInWorld )
			return false;
		auto* ptr = new ( std::nothrow ) DestructibleStructure( s );
		if ( !ptr )
			return false;
		if ( !scratch ) {
			auto* sc = new ( std::nothrow ) FractureResult();
			if ( !sc ) {
				delete ptr;
				return false;
			}
			scratch.reset( sc );
		}
		items[count++].reset( ptr );
		return true;
	}

	DestructibleStructure* find( uint32_t structureId ) noexcept {
		for ( uint32_t i = 0; i < count; ++i )
			if ( items[i]->id == structureId )
				return items[i].get();
		return nullptr;
	}

	const DestructibleStructure* find( uint32_t structureId ) const noexcept {
		for ( uint32_t i = 0; i < count; ++i )
			if ( items[i]->id == structureId )
				return items[i].get();
		return nullptr;
	}

	// Pure fx::Effect applying an impact to a specific structure ID and publishing all typed events!
	// Solves directly into pre-allocated scratch (0 stack FractureResult, 0 large value copies, 0 steady-state allocs!).
	[[nodiscard]] auto applyImpactEffect( uint32_t structureId, const StructuralImpact& impact,
										  const DestructionStyle& style = DestructionStyle::realismDefault(),
										  const DebrisLodBudget& budget = {} ) {
		return fx::defer<const FractureResult*, DestructionError, events::EventRuntime>(
			[this, structureId, impact, style, budget](
				const events::EventRuntime& rt ) -> fx::Result<const FractureResult*, DestructionError> {
				auto* s = find( structureId );
				if ( !s )
					return fx::Result<const FractureResult*, DestructionError>::failure(
						DestructionError::StructureNotFound );
				if ( !scratch ) {
					auto* sc = new ( std::nothrow ) FractureResult();
					if ( !sc )
						return fx::Result<const FractureResult*, DestructionError>::failure(
							DestructionError::CapacityExceeded );
					scratch.reset( sc );
				}
				auto solved = s->applyImpactInto( impact, *scratch, style, budget );
				if ( !solved )
					return fx::Result<const FractureResult*, DestructionError>::failure( solved.error() );
				auto emitted = emitFractureEventsDirect( *scratch, rt );
				if ( !emitted )
					return fx::Result<const FractureResult*, DestructionError>::failure( emitted.error() );
				return fx::Result<const FractureResult*, DestructionError>::success( scratch.get() );
			} );
	}

	// Zero-copy caller-owned output variant of applyImpactEffect.
	[[nodiscard]] auto applyImpactIntoEffect( uint32_t structureId, const StructuralImpact& impact,
											  FractureResult& out,
											  const DestructionStyle& style = DestructionStyle::realismDefault(),
											  const DebrisLodBudget& budget = {} ) {
		return fx::defer<fx::Unit, DestructionError, events::EventRuntime>(
			[this, structureId, impact, outPtr = &out, style,
			 budget]( const events::EventRuntime& rt ) -> fx::Result<fx::Unit, DestructionError> {
				auto* s = find( structureId );
				if ( !s )
					return fx::Result<fx::Unit, DestructionError>::failure(
						DestructionError::StructureNotFound );
				auto solved = s->applyImpactInto( impact, *outPtr, style, budget );
				if ( !solved )
					return fx::Result<fx::Unit, DestructionError>::failure( solved.error() );
				auto emitted = emitFractureEventsDirect( *outPtr, rt );
				if ( !emitted )
					return fx::Result<fx::Unit, DestructionError>::failure( emitted.error() );
				return fx::Result<fx::Unit, DestructionError>::success( fx::Unit{} );
			} );
	}

	// Broadcasts a spatial impact to all structures whose AABB overlaps the hit point (zero allocs!).
	fx::Result<uint32_t, DestructionError> dispatchSpatialImpact( const StructuralImpact& impact,
																  const DestructionStyle& style,
																  const DebrisLodBudget& budget,
																  const events::EventRuntime& rt ) noexcept {
		uint32_t totalBroken = 0;
		const float marginCm =
			( impact.modality == combat::HitModality::Shockwave ) ? impact.blastRadiusCm : 45.f;
		for ( uint32_t i = 0; i < count; ++i ) {
			auto& s = *items[i];
			const V3 localPt = s.toLocalPoint( impact.worldPosCm );
			if ( !s.nearLocalPoint( localPt, marginCm ) )
				continue;
			if ( !scratch ) {
				auto* sc = new ( std::nothrow ) FractureResult();
				if ( !sc )
					return fx::Result<uint32_t, DestructionError>::failure(
						DestructionError::CapacityExceeded );
				scratch.reset( sc );
			}
			auto solved = s.applyImpactInto( impact, *scratch, style, budget );
			if ( !solved )
				return fx::Result<uint32_t, DestructionError>::failure( solved.error() );
			totalBroken += scratch->brokenBonds;
			if ( scratch->brokenBonds > 0 || scratch->detachedCells > 0 ) {
				auto emitted = emitFractureEventsDirect( *scratch, rt );
				if ( !emitted )
					return fx::Result<uint32_t, DestructionError>::failure( emitted.error() );
			}
		}
		return fx::Result<uint32_t, DestructionError>::success( totalBroken );
	}
};
static_assert( sizeof( DestructionWorld ) <= 4096 );

// Compact binding struct so the resulting TickEffect closure stays <= 48 bytes
// (easily inside tick::TickEffect's 128-byte zero-allocation SBO inline buffer!).
struct DestructionTickBinding {
	DestructionWorld* world = nullptr;
	events::EventCursor<events::CombatImpactEvent>* combatCursor = nullptr;
	events::EventCursor<events::RigidContactEvent>* rigidCursor = nullptr;
	const DestructionStyle* style = nullptr;
	const DebrisLodBudget* budget = nullptr;
	uint64_t* handledImpactsCounter = nullptr;
};

// Event-Driven 0 Hz TickEffect for Domain::FractureDeformation:
//   - Executes 0 times when idle (0 CPU!)
//   - Wakes at exact causal nanosecond on CombatImpactEvent or RigidContactEvent
//   - Drains both multi-rate streams and emits StructureBreached / DebrisDetached / DestructionDust / HtnAlert!
[[nodiscard]] inline auto makeFractureTickEffect( DestructionTickBinding bind ) {
	return fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>(
		[bind]( const tick::TickEnv& env ) -> fx::Result<tick::TickOutcome, tick::TickError> {
			if ( !bind.world )
				return fx::Result<tick::TickOutcome, tick::TickError>::failure(
					tick::TickError::domainFault( tick::domainId( tick::Domain::FractureDeformation ), 1u ) );
			const auto& rt = env.get<events::EventRuntime>();
			const DestructionStyle effStyle = bind.style ? *bind.style : DestructionStyle::realismDefault();
			const DebrisLodBudget effBudget = bind.budget ? *bind.budget : DebrisLodBudget{};

			if ( bind.combatCursor ) {
				auto sliceRes = events::drainEffect( *bind.combatCursor ).run( rt );
				if ( !sliceRes )
					return fx::Result<tick::TickOutcome, tick::TickError>::failure( tick::TickError::fromEvent(
						sliceRes.error(), tick::domainId( tick::Domain::FractureDeformation ) ) );
				const auto slice = sliceRes.value();
				for ( size_t i = 0; i < slice.size(); ++i ) {
					const auto& ev = slice[i].payload;
					if ( ev.energyJ <= 0.f )
						continue;
					StructuralImpact imp{};
					imp.worldPosCm = V3{ ev.worldPosCm[0], ev.worldPosCm[1], ev.worldPosCm[2] };
					const V3 rawN{ ev.normal[0], ev.normal[1], ev.normal[2] };
					imp.normal = combat::safeNormalize( rawN, V3{ 1.f, 0.f, 0.f } );
					imp.impulseNs = ( -imp.normal ) * ev.impulseNs;
					imp.energyJ = ev.energyJ;
					imp.modality = ( ev.modality <= static_cast<uint8_t>( combat::HitModality::Acoustic ) )
									   ? static_cast<combat::HitModality>( ev.modality )
									   : combat::HitModality::Blunt;
					auto res = bind.world->dispatchSpatialImpact( imp, effStyle, effBudget, rt );
					if ( !res )
						return fx::Result<tick::TickOutcome, tick::TickError>::failure(
							tick::TickError::domainFault( tick::domainId( tick::Domain::FractureDeformation ),
														  uint32_t( res.error() ) + 10u ) );
					if ( bind.handledImpactsCounter )
						++( *bind.handledImpactsCounter );
				}
			}

			if ( bind.rigidCursor ) {
				auto sliceRes = events::drainEffect( *bind.rigidCursor ).run( rt );
				if ( !sliceRes )
					return fx::Result<tick::TickOutcome, tick::TickError>::failure( tick::TickError::fromEvent(
						sliceRes.error(), tick::domainId( tick::Domain::FractureDeformation ) ) );
				const auto slice = sliceRes.value();
				for ( size_t i = 0; i < slice.size(); ++i ) {
					const auto& ev = slice[i].payload;
					if ( ev.energyJ <= 0.f )
						continue;
					StructuralImpact imp{};
					imp.worldPosCm = V3{ ev.worldPosCm[0], ev.worldPosCm[1], ev.worldPosCm[2] };
					const V3 rawN{ ev.normal[0], ev.normal[1], ev.normal[2] };
					imp.normal = combat::safeNormalize( rawN, V3{ 1.f, 0.f, 0.f } );
					imp.impulseNs = ( -imp.normal ) * ev.impulseNs;
					imp.energyJ = ev.energyJ;
					imp.modality = combat::HitModality::Blunt;
					auto res = bind.world->dispatchSpatialImpact( imp, effStyle, effBudget, rt );
					if ( !res )
						return fx::Result<tick::TickOutcome, tick::TickError>::failure(
							tick::TickError::domainFault( tick::domainId( tick::Domain::FractureDeformation ),
														  uint32_t( res.error() ) + 20u ) );
					if ( bind.handledImpactsCounter )
						++( *bind.handledImpactsCounter );
				}
			}

			return fx::Result<tick::TickOutcome, tick::TickError>::success( tick::TickOutcome::keepRunning() );
		} );
}

// ============================================================================
// Ready-to-Use Physically Calibrated Procedural Architectural Builders
// ============================================================================

namespace detail {

inline void invalidateBuiltStructure( DestructibleStructure& s ) noexcept {
	s.clearGraphState();
	s.cellCount = 0u;
	s.intactCellMask.reset();
	s.anchoredMask.reset();
	s.localMinCm = V3{ 1.e9f, 1.e9f, 1.e9f };
	s.localMaxCm = V3{ -1.e9f, -1.e9f, -1.e9f };
	s.totalInitialShelterAreaM2 = 0.f;
}

} // namespace detail

// 1. Stacked ashlar limestone masonry pillar with gravity-clamped lime mortar bed seams.
inline DestructibleStructure buildMasonryPillar( uint32_t id, V3 worldOriginCm, float widthCm = 60.f,
												 float heightCm = 320.f, uint32_t courses = 8,
												 uint32_t seed = 101 ) noexcept {
	DestructibleStructure s{};
	s.id = id;
	s.seed = seed;
	s.setPose( worldOriginCm, 0.f );
	const uint32_t n = std::clamp( courses, 2u, 16u );
	const float courseH = heightCm / float( n );
	bool ok = true;
	for ( uint32_t i = 0; i < n; ++i ) {
		const float zMid = ( float( i ) + 0.5f ) * courseH;
		ok = ok && s.addCell( StructuralMaterialKind::MasonryStone, V3{ 0.f, 0.f, zMid },
							  V3{ widthCm, widthCm, courseH }, i == 0, V3{ 0.f, 0.f, 1.f }, true );
	}
	if ( !ok || !s.finalizeGraph() )
		detail::invalidateBuiltStructure( s );
	return s;
}

// 2. Twin-pier stone archway + voussoir lintel + crown keystone.
//    Intact arch is 100% statically stable via dual-pier compression; destroying one pier
//    triggers authentic gravitational cantilever bending collapse of the unsupported span!
inline DestructibleStructure buildStoneArchway( uint32_t id, V3 worldOriginCm, float spanCm = 240.f,
												float pierHeightCm = 220.f, float thicknessCm = 55.f,
												uint32_t seed = 202 ) noexcept {
	DestructibleStructure s{};
	s.id = id;
	s.seed = seed;
	s.setPose( worldOriginCm, 0.f );

	const float halfSpan = spanCm * 0.5f;
	const float courseH = pierHeightCm * 0.25f;
	bool ok = true;

	// Left pier (4 courses, base anchored)
	for ( uint32_t i = 0; i < 4; ++i ) {
		ok = ok && s.addCell( StructuralMaterialKind::MasonryStone,
							  V3{ -halfSpan, 0.f, ( float( i ) + 0.5f ) * courseH },
							  V3{ thicknessCm, thicknessCm, courseH }, i == 0 );
	}
	// Right pier (4 courses, base anchored)
	for ( uint32_t i = 0; i < 4; ++i ) {
		ok = ok && s.addCell( StructuralMaterialKind::MasonryStone,
							  V3{ halfSpan, 0.f, ( float( i ) + 0.5f ) * courseH },
							  V3{ thicknessCm, thicknessCm, courseH }, i == 0 );
	}
	// 5 contiguous arch/voussoir crown blocks spanning from left pier outer edge to right pier outer edge
	const float totalArchLen = spanCm + thicknessCm;
	const float blockW = totalArchLen / 5.f;
	const float archZ = pierHeightCm + thicknessCm * 0.5f;
	for ( uint32_t k = 0; k < 5; ++k ) {
		const float x = -0.5f * totalArchLen + ( float( k ) + 0.5f ) * blockW;
		ok = ok && s.addCell( StructuralMaterialKind::MasonryStone, V3{ x, 0.f, archZ },
							  V3{ blockW, thicknessCm, thicknessCm }, false );
	}
	if ( !ok || !s.finalizeGraph() )
		detail::invalidateBuiltStructure( s );
	return s;
}

// 3. Orthotropic Timber Gallery: anchored rear wall ledger + front vertical timber posts
//    (grain Z) + transverse timber joists (grain Y) + overhanging stone-flagged balcony deck.
//    Intact gallery is statically stable via dual support; severing front posts overloads the
//    rear timber mortise joints under cantilever bending!
inline DestructibleStructure buildTimberGallery( uint32_t id, V3 worldOriginCm, float spanCm = 300.f,
												 float depthCm = 180.f, float heightCm = 240.f,
												 uint32_t seed = 303 ) noexcept {
	DestructibleStructure s{};
	s.id = id;
	s.seed = seed;
	s.setPose( worldOriginCm, 0.f );

	const float postW = 14.f;
	const float beamH = 16.f;
	const float deckH = 16.f;
	const float bayW = spanCm / 3.f;
	const float postXs[3] = { -bayW, 0.f, bayW };
	bool ok = true;

	// Rear anchored timber ledger blocks along y = 0 (wall attachment, grain along X)
	for ( int p = 0; p < 3; ++p ) {
		ok = ok && s.addCell( StructuralMaterialKind::Timber, V3{ postXs[p], 0.f, heightCm },
							  V3{ postW * 1.5f, 20.f, beamH }, true, V3{ 1.f, 0.f, 0.f } );
	}
	// 3 Front vertical support posts at y = depthCm (3 vertical segments each, bottom anchored; grain along Z!)
	const float segH = ( heightCm - beamH * 0.5f ) / 3.f;
	for ( int p = 0; p < 3; ++p ) {
		for ( uint32_t k = 0; k < 3; ++k ) {
			ok = ok && s.addCell( StructuralMaterialKind::Timber,
								  V3{ postXs[p], depthCm, ( float( k ) + 0.5f ) * segH },
								  V3{ postW, postW, segH }, k == 0, V3{ 0.f, 0.f, 1.f } );
		}
	}
	// 3 Transverse timber joists spanning y = 10 cm .. depthCm + postW/2 (grain along Y!)
	const float joistStartY = 10.f;
	const float joistEndY = depthCm + postW * 0.5f;
	const float joistLen = joistEndY - joistStartY;
	for ( int p = 0; p < 3; ++p ) {
		ok = ok && s.addCell( StructuralMaterialKind::Timber,
							  V3{ postXs[p], joistStartY + joistLen * 0.5f, heightCm },
							  V3{ postW, joistLen, beamH }, false, V3{ 0.f, 1.f, 0.f } );
	}
	// 3x3 bay grid of heavy stone-flagged overhanging gallery deck slabs resting across the timber joists
	const float deckZ = heightCm + beamH * 0.5f + deckH * 0.5f;
	const uint32_t slabRows = 3;
	const float slabDepth = joistLen / float( slabRows );
	for ( int b = 0; b < 3; ++b ) {
		for ( uint32_t r = 0; r < slabRows; ++r ) {
			const float py = joistStartY + ( float( r ) + 0.5f ) * slabDepth;
			ok = ok && s.addCell( StructuralMaterialKind::MasonryStone, V3{ postXs[b], py, deckZ },
								  V3{ bayW, slabDepth, deckH }, false, V3{ 1.f, 0.f, 0.f } );
		}
	}
	if ( !ok || !s.finalizeGraph() )
		detail::invalidateBuiltStructure( s );
	return s;
}

// 4. Ductile Cast/Wrought Iron Balustrade: anchored end newel posts + top/bottom rails + balusters.
//    Bends plastically under heavy impacts before tearing at ultimate ductile strain!
inline DestructibleStructure buildCastIronBalustrade( uint32_t id, V3 worldOriginCm, float lengthCm = 240.f,
													  float heightCm = 105.f, uint32_t seed = 404 ) noexcept {
	DestructibleStructure s{};
	s.id = id;
	s.seed = seed;
	s.setPose( worldOriginCm, 0.f );

	const float postW = 10.f;
	const float railH = 6.f;
	const float halfL = lengthCm * 0.5f;
	bool ok = true;

	// Anchored end newel posts
	ok = ok && s.addCell( StructuralMaterialKind::CastWroughtIron, V3{ -halfL, 0.f, heightCm * 0.5f },
						  V3{ postW, postW, heightCm }, true );
	ok = ok && s.addCell( StructuralMaterialKind::CastWroughtIron, V3{ halfL, 0.f, heightCm * 0.5f },
						  V3{ postW, postW, heightCm }, true );

	// 4 top rail segments + 4 bottom rail segments between newel posts
	const float clearSpan = lengthCm - postW;
	const float segL = clearSpan / 4.f;
	const float topZ = heightCm - railH * 0.5f;
	const float botZ = 18.f;
	for ( uint32_t i = 0; i < 4; ++i ) {
		const float x = -0.5f * clearSpan + ( float( i ) + 0.5f ) * segL;
		ok = ok && s.addCell( StructuralMaterialKind::CastWroughtIron, V3{ x, 0.f, topZ },
							  V3{ segL, 6.f, railH }, false );
		ok = ok && s.addCell( StructuralMaterialKind::CastWroughtIron, V3{ x, 0.f, botZ },
							  V3{ segL, 6.f, railH }, false );
	}
	// 3 vertical balusters bridging bottom rail to top rail
	const float balH = ( topZ - railH * 0.5f ) - ( botZ + railH * 0.5f );
	const float balZ = ( topZ + botZ ) * 0.5f;
	for ( uint32_t i = 1; i <= 3; ++i ) {
		const float x = -0.5f * clearSpan + float( i ) * segL;
		ok = ok && s.addCell( StructuralMaterialKind::CastWroughtIron, V3{ x, 0.f, balZ },
							  V3{ 4.5f, 4.5f, balH }, false );
	}
	if ( !ok || !s.finalizeGraph() )
		detail::invalidateBuiltStructure( s );
	return s;
}

// 5. Architectural Leaded Glass Window: anchored stone sill/jambs framing a cols x rows grid of
//    leaded glass panes with radial/concentric spiderweb fracture lines!
inline DestructibleStructure buildLeadedGlassWindow( uint32_t id, V3 worldOriginCm, float widthCm = 140.f,
													 float heightCm = 190.f, uint32_t cols = 4,
													 uint32_t rows = 5, uint32_t seed = 505 ) noexcept {
	DestructibleStructure s{};
	s.id = id;
	s.seed = seed;
	s.setPose( worldOriginCm, 0.f );

	const uint32_t cCount = std::clamp( cols, 2u, 6u );
	const uint32_t rCount = std::clamp( rows, 2u, 6u );
	const float frameT = 12.f;
	const float paneT = 2.4f;
	const float paneW = widthCm / float( cCount );
	const float paneH = heightCm / float( rCount );
	bool ok = true;

	// Anchored perimeter masonry sill, lintel, and side jambs
	ok = ok && s.addCell( StructuralMaterialKind::MasonryStone, V3{ 0.f, 0.f, -frameT * 0.5f },
						  V3{ widthCm + 2.f * frameT, 16.f, frameT }, true );
	ok = ok && s.addCell( StructuralMaterialKind::MasonryStone, V3{ 0.f, 0.f, heightCm + frameT * 0.5f },
						  V3{ widthCm + 2.f * frameT, 16.f, frameT }, true );
	ok = ok && s.addCell( StructuralMaterialKind::MasonryStone,
						  V3{ -widthCm * 0.5f - frameT * 0.5f, 0.f, heightCm * 0.5f },
						  V3{ frameT, 16.f, heightCm }, true );
	ok = ok && s.addCell( StructuralMaterialKind::MasonryStone,
						  V3{ widthCm * 0.5f + frameT * 0.5f, 0.f, heightCm * 0.5f },
						  V3{ frameT, 16.f, heightCm }, true );

	// Interior grid of leaded glass panes
	for ( uint32_t r = 0; r < rCount; ++r ) {
		for ( uint32_t c = 0; c < cCount; ++c ) {
			const float x = -widthCm * 0.5f + ( float( c ) + 0.5f ) * paneW;
			const float z = ( float( r ) + 0.5f ) * paneH;
			ok = ok && s.addCell( StructuralMaterialKind::LeadedGlass, V3{ x, 0.f, z },
								  V3{ paneW, paneT, paneH }, false );
		}
	}
	if ( !ok || !s.finalizeGraph( 1.25f, true ) )
		detail::invalidateBuiltStructure( s );
	return s;
}

} // namespace engine::world::destruction
