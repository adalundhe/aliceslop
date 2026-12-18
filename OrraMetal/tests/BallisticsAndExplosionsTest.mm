// Live Apple Silicon Metal 3.1 GPU + C++20 CPU Verification Suite for OrraMetal
// Wave B Lane 6: All-Era Ballistics, Firearms, Explosions & Fragmentation Engine:
//   Suite 0: Exact 64 B/48 B POD ABI, Strict Mirrored JSON Configs & Negative Override Controls
//   Suite 1: All-Era Firearms (Longbow vs Compound, Dry vs Wet Flintlock, Percussion, Cannon Canister,
//            Revolver Gap Bleed, 9mm Subsonic vs 5.56 Supersonic Mach Crack Separation, Suppressors,
//            Shotgun Choke Dispersion, HMG Barrel Heating Drift & Cook-Off, Mortar/Coriolis,
//            RPG Rocket Burn + Backblast, Guided ATGM PN Intercept, Mach-7 Railgun Zero-Tunneling CCD,
//            Directed-Energy Laser Atmospheric Attenuation)
//   Suite 2: 6-DOF External Ballistics (G7 vs G1 Mach Drag, Altitude Air Density, PhysicalFieldBus
//            Wind Drift, Miller Gyroscopic Stability Sg, Spin Drift & Tumbling Yaw Drag Spike)
//   Suite 3: Terminal Ballistics (Stratified Steel+Wood+Concrete + StratifiedInterior.h Bridge,
//            Birkhoff/Hutchings Steel & Water Ricochet, Backface Spall Cone, Biological Wound Cavity
//            & Arterial/Venous Blood Deposit Emission into PhysicalFieldBus)
//   Suite 4: Multi-Regime Explosions (Kingery-Bulmash TNT Benchmarks, Rankine-Hugoniot Reflection,
//            Friedlander Integral Oracle, Black Powder vs Thermobaric vs Flashbang vs Underwater Cole
//            vs HEAT Jet vs White Phosphorus, Gurney Velocity & Mott 1947 Mass Conservation + Skew,
//            Cratering, Oil-Slick Ignition & Sympathetic + Delayed Thermal Cook-Off Chain)
//   Suite 5: Live Apple Silicon Metal 3.1 -Werror Shaders, 10,000-Fragment GPU==CPU Parity,
//            Throughput Measurement & Zero Steady-State Heap Allocation Proof

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Combat/Ballistics/BallisticsAndFirearms.hpp"
#include "Engine/Combat/Ballistics/ExplosionsAndFragmentation.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Materials/Frontier/StratifiedInterior.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <new>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::core::fields;
using namespace engine::combat::ballistics;

void need( bool ok, std::string_view msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full( msg );
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::filesystem::path resolveOrraRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::exists( cur / "OrraMetal/Engine/Combat/Ballistics/BallisticsAndFirearms.h",
									  ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::exists( cur / "Engine/Combat/Ballistics/BallisticsAndFirearms.h", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

std::string loadMetalWithInlinedHeaders( const std::filesystem::path& orraRoot, const std::string& relPath,
										 std::vector<std::string>& seen ) {
	for ( const auto& s : seen ) {
		if ( s == relPath ) {
			return {};
		}
	}
	seen.push_back( relPath );

	const std::filesystem::path fullPath = orraRoot / relPath;
	std::ifstream file( fullPath );
	need( bool( file ), "Unable to open Metal source/header: " + fullPath.string() );

	std::ostringstream out;
	std::string line;
	while ( std::getline( file, line ) ) {
		if ( line.find( "#pragma once" ) != std::string::npos ) {
			continue;
		}
		const size_t incPos = line.find( "#include \"" );
		if ( incPos != std::string::npos ) {
			const size_t qStart = incPos + 10u;
			const size_t qEnd = line.find( '"', qStart );
			if ( qEnd != std::string::npos ) {
				const std::string incRel = line.substr( qStart, qEnd - qStart );
				out << loadMetalWithInlinedHeaders( orraRoot, incRel, seen ) << '\n';
				continue;
			}
		}
		out << line << '\n';
	}
	return out.str();
}

id<MTLLibrary> compileMetalStrict31( id<MTLDevice> gpu, const std::filesystem::path& orraRoot,
									 const std::string& relMetalPath ) {
	std::vector<std::string> seen;
	const std::string src = loadMetalWithInlinedHeaders( orraRoot, relMetalPath, seen );
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, "Metal 3.1 compile failed for " + relMetalPath, err );
	need( err == nil, "Metal 3.1 compile emitted warning (-Werror) for " + relMetalPath, err );
	return lib;
}

float relOrAbsErr( float a, float b ) noexcept {
	return std::fabs( a - b ) / std::max( 1.0f, std::fabs( b ) );
}

// ============================================================================
// Suite 0: ABI, Strict Mirrored JSON Configs & Negative Override Controls
// ============================================================================
void testSuite0AbiAndMirroredConfigs() {
	static_assert( sizeof( ProjectileStateGpu ) == 64u );
	static_assert( alignof( ProjectileStateGpu ) == 16u );
	static_assert( sizeof( BallisticStepParamsGpu ) == 64u );
	static_assert( sizeof( BallisticColliderGpu ) == 64u );
	static_assert( sizeof( ProjectileHitGpu ) == 48u );
	static_assert( sizeof( AcousticListenerQueryGpu ) == 48u );
	static_assert( sizeof( AcousticArrivalResultGpu ) == 32u );
	static_assert( sizeof( ExplosiveRegimePropsGpu ) == 64u );
	static_assert( sizeof( ExplosionEventGpu ) == 64u );
	static_assert( sizeof( BlastQueryPointGpu ) == 32u );
	static_assert( sizeof( BlastSampleGpu ) == 48u );
	static_assert( sizeof( ShrapnelSpawnParamsGpu ) == 64u );

	const std::filesystem::path root = resolveOrraRoot();

	ConfigRegistry reg( root );
	auto balRes = BallisticsAndFirearmsConfig::loadDefaultConfig( reg );
	need( bool( balRes ), "Failed loading ballistics_and_firearms_config.json: " +
							  ( balRes ? std::string{} : balRes.error().format() ) );
	const BallisticsAndFirearmsConfig& balCfg = *balRes.value();
	need( balCfg.maxActiveProjectiles == 65536u, "Unexpected default max_active_projectiles" );
	need( balCfg.enableSweptCcd && balCfg.enableWindFieldCoupling && balCfg.enableBloodDepositEmission,
		  "Expected ballistics features enabled by default" );

	auto expRes = ExplosionsAndFragmentationConfig::loadDefaultConfig( reg );
	need( bool( expRes ), "Failed loading explosions_and_fragmentation_config.json: " +
							  ( expRes ? std::string{} : expRes.error().format() ) );
	const ExplosionsAndFragmentationConfig& expCfg = *expRes.value();
	need( expCfg.maxShrapnelPerDetonation == 16384u, "Unexpected default max_shrapnel_per_detonation" );
	need( expCfg.enableMottShrapnelSpawning && expCfg.enableSympatheticCookoff,
		  "Expected explosions features enabled by default" );

	// Positive programmatic partial override.
	reg.setEngineOverrideJson( "Combat/Ballistics/BallisticsAndFirearms",
							   R"({"max_active_projectiles": 32768, "barrel_cookoff_temp_k": 510.0})" );
	auto balOv = BallisticsAndFirearmsConfig::loadDefaultConfig( reg );
	need( bool( balOv ), "Positive override failed" );
	need( balOv.value()->maxActiveProjectiles == 32768u &&
			  std::fabs( balOv.value()->barrelCookoffTempK - 510.0f ) < 1e-3f,
		  "Positive override did not take effect" );

	// Negative override 1: Unknown key rejected by finishStrict().
	{
		ConfigRegistry neg( root );
		neg.setEngineOverrideJson( "Combat/Ballistics/BallisticsAndFirearms",
								   R"({"unknown_ballistics_knob": 42})" );
		auto r = BallisticsAndFirearmsConfig::loadDefaultConfig( neg );
		need( !r && r.error().code == ConfigErrorCode::UnknownKey,
			  "Expected UnknownKey on unknown ballistics override" );
	}
	// Negative override 2: Range violation rejected.
	{
		ConfigRegistry neg( root );
		neg.setEngineOverrideJson( "Combat/Ballistics/BallisticsAndFirearms",
								   R"({"max_active_projectiles": 4})" );
		auto r = BallisticsAndFirearmsConfig::loadDefaultConfig( neg );
		need( !r && r.error().code == ConfigErrorCode::RangeViolation,
			  "Expected RangeViolation on out-of-range max_active_projectiles" );
	}
	// Negative override 3: Schema version mismatch rejected.
	{
		ConfigRegistry neg( root );
		neg.setEngineOverrideJson( "Combat/Ballistics/BallisticsAndFirearms", R"({"schema_version": 2})" );
		auto r = BallisticsAndFirearmsConfig::loadDefaultConfig( neg );
		need( !r && r.error().code == ConfigErrorCode::SchemaVersionMismatch,
			  "Expected SchemaVersionMismatch on schema_version=2" );
	}
	// Negative override 4: Type mismatch rejected.
	{
		ConfigRegistry neg( root );
		neg.setEngineOverrideJson( "Combat/Ballistics/BallisticsAndFirearms",
								   R"({"enable_ricochet": "true"})" );
		auto r = BallisticsAndFirearmsConfig::loadDefaultConfig( neg );
		need( !r && r.error().code == ConfigErrorCode::TypeMismatch,
			  "Expected TypeMismatch on string boolean override" );
	}
	// Negative overrides on Explosions config.
	{
		ConfigRegistry neg( root );
		neg.setEngineOverrideJson( "Combat/Ballistics/ExplosionsAndFragmentation",
								   R"({"bogus_blast_key": 1})" );
		auto r = ExplosionsAndFragmentationConfig::loadDefaultConfig( neg );
		need( !r && r.error().code == ConfigErrorCode::UnknownKey,
			  "Expected UnknownKey on explosions override" );
	}
	{
		ConfigRegistry neg( root );
		neg.setEngineOverrideJson( "Combat/Ballistics/ExplosionsAndFragmentation",
								   R"({"mott_constant_b": 4.5})" );
		auto r = ExplosionsAndFragmentationConfig::loadDefaultConfig( neg );
		need( !r && r.error().code == ConfigErrorCode::RangeViolation,
			  "Expected RangeViolation on out-of-range mott_constant_b" );
	}

	std::printf(
		"[PASS] Suite 0: Exact 64B/48B POD ABI, mirrored JSON configs & 6 negative override checks\n" );
}

// ============================================================================
// Suite 1: All-Era Firearms & Propellant Internal Ballistics
// ============================================================================
void testSuite1AllEraFirearms() {
	const std::filesystem::path root = resolveOrraRoot();
	ConfigRegistry reg( root );
	const BallisticsAndFirearmsConfig& cfg = *BallisticsAndFirearmsConfig::loadDefaultConfig( reg ).value();

	PhysicalFieldBus bus;
	PhysicalFieldBusConfig busCfg{};
	bus.initialize( busCfg );

	BallisticsEngine eng( cfg );

	// 1A. Pre-Gunpowder: Longbow vs Compound Bow (cam let-off stores more energy at equal peak draw weight).
	{
		const FirearmSpec longbow = makeFirearmPreset( FirearmPresetId::EnglishLongbow );
		const FirearmSpec compound = makeFirearmPreset( FirearmPresetId::CompoundBow );
		float eLong = 0.0f, freqLong = 0.0f;
		float eComp = 0.0f, freqComp = 0.0f;
		const float vLong = evalBowLaunchSpeedMps( longbow, longbow.cartridge.massKg, &eLong, &freqLong );
		const float vComp = evalBowLaunchSpeedMps( compound, compound.cartridge.massKg, &eComp, &freqComp );
		need( eComp > eLong * 1.35f, "Compound cam let-off must store strictly more energy than longbow" );
		need( vComp > vLong + 12.0f, "Compound bow arrow must launch faster than equal-peak longbow" );
		need( freqLong > 40.0f && freqComp > 40.0f,
			  "Expected positive archer's paradox lateral spine frequency" );
		need( 0.5f * longbow.cartridge.massKg * vLong * vLong < eLong,
			  "Arrow kinetic energy must not exceed stored bow elastic energy" );

		// Exercise Sling, Recurve, Crossbow, Torsion Ballista, Trebuchet presets.
		for ( const FirearmPresetId pid :
			  { FirearmPresetId::Sling, FirearmPresetId::RecurveBow, FirearmPresetId::HeavyCrossbow,
				FirearmPresetId::TorsionBallista, FirearmPresetId::CounterweightTrebuchet } ) {
			const FirearmSpec sp = makeFirearmPreset( pid );
			WeaponRuntimeState st{};
			st.ammoInMagazine = 1u;
			const auto fr = eng.triggerWeapon( sp, st, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0.2f } );
			need( fr.launchedImmediately && fr.projectilesSpawned == 1u && fr.effectiveMuzzleVelMps > 20.0f,
				  "Pre-gunpowder weapon failed to launch" );
		}
		eng.resetSimulation();
	}

	// 1B. Black-Powder: Dry vs Wet Flintlock pan ignition delay, fouling, smoke & wet misfire; Percussion &
	// Canister.
	{
		struct WeatherFixture {
			float rainMmHr = 0.0f;
			float rh01 = 0.35f;
			float filmMm = 0.0f;
			float sat01 = 0.0f;
		};
		WeatherFixture wx{};
		auto thermalCb = []( void* ctx, simd_float3, ThermalSample& out ) noexcept -> bool {
			const auto* w = static_cast<const WeatherFixture*>( ctx );
			out.temperatureK = 288.15f;
			out.relativeHumidity01 = w->rh01;
			out.rainRateMmHr = w->rainMmHr;
			return true;
		};
		auto liqCb = []( void* ctx, simd_float3, SurfaceLiquidSample& out ) noexcept -> bool {
			const auto* w = static_cast<const WeatherFixture*>( ctx );
			out.filmThicknessMm = w->filmMm;
			out.poreSaturation01 = w->sat01;
			return true;
		};
		const auto hTh = bus.thermalPhase().registerProducer( thermalCb, &wx );
		const auto hLq = bus.surfaceLiquid().registerProducer( liqCb, &wx );

		const FirearmSpec flint = makeFirearmPreset( FirearmPresetId::FlintlockMusket );
		uint32_t dryMisfires = 0u;
		uint32_t dryFires = 0u;
		float observedDelay = 0.0f;
		float observedFouling = 0.0f;
		bool sawSmoke = false;

		WeaponRuntimeState dryState{};
		dryState.rngState = 0x11223344u;
		for ( uint32_t i = 0u; i < 200u; ++i ) {
			dryState.ammoInMagazine = 1u;
			dryState.cycleCooldownSec = 0.0f;
			dryState.panFlashPending = false;
			const auto trig =
				eng.triggerWeapon( flint, dryState, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0 }, &bus );
			if ( trig.misfired ) {
				++dryMisfires;
			} else if ( trig.panFlashQueued ) {
				need( trig.panIgnitionDelaySec >= 0.039f && trig.panIgnitionDelaySec <= 0.081f,
					  "Flintlock pan ignition delay must be within 40-80 ms" );
				observedDelay = trig.panIgnitionDelaySec;
				// Advance through pan ignition delay -> main charge launches!
				const auto fire = eng.stepWeaponState( flint, dryState, 0.085f, &bus );
				need( fire.launchedImmediately && fire.projectilesSpawned == 1u,
					  "Flintlock failed to fire after pan delay" );
				++dryFires;
				sawSmoke = sawSmoke || fire.smokeCloudEmitted;
				observedFouling = dryState.fouling01;
			}
			// Periodically swab barrel so fouling stays bounded during dry batch.
			if ( ( i % 10u ) == 9u ) {
				dryState.fouling01 = 0.0f;
			}
		}
		need( dryFires > 160u && sawSmoke && observedFouling > 0.0f && observedDelay >= 0.040f,
			  "Dry flintlock must fire reliably with pan delay, fouling, and sulfur smoke" );

		// Heavy rain & wet powder -> sharp jump in wet-powder misfires!
		wx.rainMmHr = 18.0f;
		wx.rh01 = 0.98f;
		wx.filmMm = 3.0f;
		wx.sat01 = 0.95f;
		uint32_t wetMisfires = 0u;
		bool sawWetKind = false;
		WeaponRuntimeState wetState{};
		wetState.rngState = 0x55667788u;
		for ( uint32_t i = 0u; i < 200u; ++i ) {
			wetState.ammoInMagazine = 1u;
			wetState.cycleCooldownSec = 0.0f;
			wetState.panFlashPending = false;
			wetState.fouling01 = 0.0f;
			const auto trig =
				eng.triggerWeapon( flint, wetState, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0 }, &bus );
			if ( trig.misfired ) {
				++wetMisfires;
				if ( trig.malfunction == WeaponMalfunctionKind::WetPowderMisfire ) {
					sawWetKind = true;
				}
			}
		}
		need( wetMisfires > 130u && wetMisfires > dryMisfires * 3u && sawWetKind,
			  "Wet flintlock must exhibit dramatically higher WetPowderMisfire rate than dry" );

		// Percussion cap in same pouring rain resists water far better & has shorter lock time.
		const FirearmSpec perc = makeFirearmPreset( FirearmPresetId::PercussionCapRifle );
		uint32_t percMisfires = 0u;
		WeaponRuntimeState percState{};
		percState.rngState = 0x55667788u;
		for ( uint32_t i = 0u; i < 200u; ++i ) {
			percState.ammoInMagazine = 1u;
			percState.cycleCooldownSec = 0.0f;
			percState.panFlashPending = false;
			const auto trig =
				eng.triggerWeapon( perc, percState, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0 }, &bus );
			if ( trig.misfired ) {
				++percMisfires;
			} else if ( trig.panFlashQueued ) {
				need( trig.panIgnitionDelaySec <= 0.013f, "Percussion cap lock time must be <= 12 ms" );
			}
		}
		need( percMisfires * 3u < wetMisfires, "Percussion cap must resist rain far better than flintlock" );

		// Smoothbore cannon canister multi-projectile volley.
		wx = WeatherFixture{};
		const FirearmSpec canister = makeFirearmPreset( FirearmPresetId::SmoothboreCannonCanister );
		WeaponRuntimeState canSt{};
		canSt.ammoInMagazine = 1u;
		canSt.rngState = 0x99aabbccu;
		(void)eng.triggerWeapon( canister, canSt, simd_float3{ 0, 0, 1.2f }, simd_float3{ 1, 0, 0 }, &bus );
		const auto canFire = eng.stepWeaponState( canister, canSt, 0.10f, &bus );
		need( canFire.projectilesSpawned == 27u, "Smoothbore cannon canister must spawn 27 shot balls" );

		(void)bus.thermalPhase().unregisterProducer( hTh );
		(void)bus.surfaceLiquid().unregisterProducer( hLq );
		eng.resetSimulation();
	}

	// 1C. Revolver cylinder gap bleed; 9mm subsonic vs 5.56 supersonic acoustic crack separation; Suppressors.
	{
		const FirearmSpec rev = makeFirearmPreset( FirearmPresetId::Revolver357 );
		WeaponRuntimeState revSt{};
		revSt.ammoInMagazine = 6u;
		const auto rFire = eng.triggerWeapon( rev, revSt, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0 } );
		need( rFire.cylinderGapFlashFraction > 0.03f &&
				  rFire.effectiveMuzzleVelMps < rev.cartridge.muzzleVelMps * 0.96f,
			  "Revolver cylinder gap must bleed velocity" );
		eng.resetSimulation();

		// 9mm subsonic: NO ballistic Mach crack.
		const FirearmSpec p9 = makeFirearmPreset( FirearmPresetId::Pistol9mmSubsonic );
		WeaponRuntimeState p9St{};
		p9St.ammoInMagazine = 15u;
		(void)eng.triggerWeapon( p9, p9St, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0 } );
		const AcousticArrivalResultGpu a9 = eng.queryAcousticArrival( 0u, simd_float3{ 150.0f, 5.0f, 1.5f } );
		need( a9.hasBallisticCrack == 0u && a9.localMach < 0.95f && a9.muzzleArrivalSec > 0.40f,
			  "9mm subsonic must not generate a supersonic ballistic Mach crack" );
		eng.resetSimulation();

		// 5.56 supersonic: Mach-cone N-wave crack arrives STRICTLY BEFORE delayed muzzle-blast boom!
		const FirearmSpec r556 = makeFirearmPreset( FirearmPresetId::Carbine556 );
		WeaponRuntimeState r556St{};
		r556St.ammoInMagazine = 30u;
		(void)eng.triggerWeapon( r556, r556St, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0 } );
		const AcousticArrivalResultGpu a556 = eng.queryAcousticArrival( 0u, simd_float3{ 150.0f, 5.0f, 1.5f } );
		need( a556.hasBallisticCrack == 1u && a556.localMach > 2.4f,
			  "5.56mm must produce a supersonic ballistic Mach crack" );
		need( a556.crackArrivalSec > 0.0f && a556.crackArrivalSec + 0.15f < a556.muzzleArrivalSec,
			  "Supersonic ballistic crack must arrive well before delayed muzzle boom" );
		need( a556.crackOverpressurePa > 20.0f && a556.crackSplDb > 120.0f,
			  "Supersonic N-wave shock amplitude must be physically significant" );
		eng.resetSimulation();

		// Suppressed supersonic 5.56 vs Suppressed subsonic .300 BLK.
		const FirearmSpec sup556 = makeFirearmPreset( FirearmPresetId::SuppressedSupersonic556 );
		WeaponRuntimeState supSt{};
		supSt.ammoInMagazine = 30u;
		(void)eng.triggerWeapon( sup556, supSt, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0 } );
		const AcousticArrivalResultGpu aSup556 =
			eng.queryAcousticArrival( 0u, simd_float3{ 150.0f, 5.0f, 1.5f } );
		need( aSup556.muzzleSplDb + 25.0f < a556.muzzleSplDb && aSup556.hasBallisticCrack == 1u,
			  "Suppressor must attenuate muzzle blast >= 25 dB while preserving supersonic crack" );
		eng.resetSimulation();

		const FirearmSpec sup300 = makeFirearmPreset( FirearmPresetId::SuppressedSubsonic300BLK );
		WeaponRuntimeState subSt{};
		subSt.ammoInMagazine = 30u;
		(void)eng.triggerWeapon( sup300, subSt, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0 } );
		const AcousticArrivalResultGpu aSub300 =
			eng.queryAcousticArrival( 0u, simd_float3{ 150.0f, 5.0f, 1.5f } );
		need( aSub300.hasBallisticCrack == 0u && aSub300.muzzleSplDb < a556.muzzleSplDb - 30.0f,
			  "Suppressed subsonic .300 BLK must eliminate ballistic crack and heavily cut muzzle SPL" );
		eng.resetSimulation();
	}

	// 1D. Shotgun 12-Gauge Choke Pellet Dispersion (Cylinder > Modified > Full) & Slug.
	{
		auto measureChokeSpreadAt30m = [&]( ShotgunChoke choke ) -> float {
			FirearmSpec sg = makeFirearmPreset( FirearmPresetId::Shotgun12GaBuckshot );
			sg.choke = choke;
			WeaponRuntimeState st{};
			st.rngState = 0xabcdef01u;
			eng.resetSimulation();
			for ( uint32_t shot = 0u; shot < 20u; ++shot ) {
				st.ammoInMagazine = 8u;
				st.cycleCooldownSec = 0.0f;
				const auto f = eng.triggerWeapon( sg, st, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0 } );
				need( f.projectilesSpawned == 9u, "00 Buckshot must spawn 9 pellets" );
			}
			double sumR2 = 0.0;
			uint32_t n = 0u;
			for ( const auto& p : eng.activeProjectiles() ) {
				const float vx = std::max( 1.0f, p.velX );
				const float dy = ( p.velY / vx ) * 30.0f;
				const float dz = ( p.velZ / vx ) * 30.0f;
				sumR2 += static_cast<double>( dy * dy + dz * dz );
				++n;
			}
			return ( n > 0u ) ? static_cast<float>( std::sqrt( sumR2 / static_cast<double>( n ) ) ) : 0.0f;
		};
		const float rCyl = measureChokeSpreadAt30m( ShotgunChoke::Cylinder );
		const float rMod = measureChokeSpreadAt30m( ShotgunChoke::Modified );
		const float rFull = measureChokeSpreadAt30m( ShotgunChoke::Full );
		need( rCyl > rMod * 1.15f && rMod > rFull * 1.15f,
			  "Shotgun 30m choke spread must satisfy Cylinder > Modified > Full" );

		const FirearmSpec slug = makeFirearmPreset( FirearmPresetId::Shotgun12GaSlug );
		WeaponRuntimeState slugSt{};
		slugSt.ammoInMagazine = 8u;
		const auto sf = eng.triggerWeapon( slug, slugSt, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0 } );
		need( sf.projectilesSpawned == 1u, "Shotgun slug must spawn exactly 1 projectile" );
		eng.resetSimulation();
	}

	// 1E. Heavy Machine Gun Thermal Barrel Heating -> MOA Dispersion Drift & Closed-Bolt Cook-Off!
	{
		const FirearmSpec hmg = makeFirearmPreset( FirearmPresetId::HeavyMachineGun50BMG );
		WeaponRuntimeState st{};
		st.ammoInMagazine = 200u;
		st.barrelTempK = cfg.ambientTemperatureK;
		const float coldMoa = eng.computeEffectiveDispersionMoa( hmg, st );
		for ( uint32_t burst = 0u; burst < 160u; ++burst ) {
			st.cycleCooldownSec = 0.0f;
			(void)eng.triggerWeapon( hmg, st, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0 } );
		}
		const float hotMoa = eng.computeEffectiveDispersionMoa( hmg, st );
		need( st.barrelTempK >= cfg.barrelCookoffTempK,
			  "160-round HMG burst must heat barrel past cook-off temp" );
		need( hotMoa > coldMoa + 3.5f, "Barrel heating must increase MOA dispersion drift significantly" );

		// Stepping without trigger pull triggers thermal cook-off on closed-bolt HMG!
		const auto cookRes = eng.stepWeaponState( hmg, st, 0.02f );
		need( cookRes.malfunction == WeaponMalfunctionKind::BarrelCookoff && cookRes.launchedImmediately &&
				  st.cookoffCount >= 1u,
			  "Overheated closed-bolt HMG must suffer thermal cook-off" );
		eng.resetSimulation();
	}

	// 1F. Mortar High-Angle + Coriolis, RPG Rocket Burn + Backblast, Guided ATGM PN Intercept,
	//     Mach-7 Railgun Zero-Tunneling Swept CCD, Directed-Energy Laser.
	{
		// Mortar high-angle solution & Coriolis deflection.
		const FirearmSpec mortar = makeFirearmPreset( FirearmPresetId::Mortar81mm );
		float elevHigh = 0.0f;
		need( solveArtilleryElevationRad( 800.0f, 0.0f, mortar.cartridge.muzzleVelMps, kBalStdGravityMps2, true,
										  elevHigh ) &&
				  elevHigh > 45.0f * kBalDegToRad,
			  "Mortar solver must return high-angle (>45 deg) elevation" );

		BallisticsAndFirearmsConfig corOffCfg = cfg;
		corOffCfg.enableCoriolis = false;
		BallisticsEngine engNoCor( corOffCfg );
		WeaponRuntimeState mSt1{}, mSt2{};
		mSt1.ammoInMagazine = 1u;
		mSt2.ammoInMagazine = 1u;
		const simd_float3 northHigh{ 0.0f, std::cos( elevHigh ), std::sin( elevHigh ) };
		(void)eng.triggerWeapon( mortar, mSt1, simd_float3{ 0, 0, 0 }, northHigh );
		(void)engNoCor.triggerWeapon( mortar, mSt2, simd_float3{ 0, 0, 0 }, northHigh );
		for ( int s = 0; s < 600; ++s ) {
			eng.step( 0.02f );
			engNoCor.step( 0.02f );
		}
		need( eng.activeProjectileCount() == 1u && engNoCor.activeProjectileCount() == 1u,
			  "Mortar shells should still be airborne at 12 s" );
		const float corDeflectX =
			std::fabs( eng.activeProjectiles()[0].posX - engNoCor.activeProjectiles()[0].posX );
		need( corDeflectX > 0.25f,
			  "Northern-hemisphere Coriolis must deflect high-angle mortar shell laterally" );
		eng.resetSimulation();

		// RPG-7 Rocket burn thrust + mass depletion + rearward backblast into PhysicalFieldBus.
		bus.beginFrame();
		const FirearmSpec rpg = makeFirearmPreset( FirearmPresetId::RocketLauncherRpg7 );
		WeaponRuntimeState rpgSt{};
		rpgSt.ammoInMagazine = 1u;
		const auto rpgFire =
			eng.triggerWeapon( rpg, rpgSt, simd_float3{ 0, 0, 1.5f }, simd_float3{ 1, 0, 0 }, &bus );
		need( rpgFire.backblastEmitted && rpgFire.projectilesSpawned == 1u,
			  "RPG-7 must emit rearward backblast impulse into PhysicalFieldBus" );
		const auto impulses = bus.velocityPressure().drainPressureImpulses();
		need( !impulses.empty() && impulses[0].overpressurePa >= 40000.0f && impulses[0].impulseDirX < -0.9f,
			  "RPG-7 backblast impulse must point rearward with hazardous overpressure" );
		const float initMass = eng.activeProjectiles()[0].massKg;
		const float initSpeed = eng.activeProjectiles()[0].velX;
		for ( int s = 0; s < 100; ++s ) {
			eng.step( 0.01f );
		}
		const float postBurnMass = eng.activeProjectiles()[0].massKg;
		const float postBurnSpeed = eng.activeProjectiles()[0].velX;
		need( postBurnMass < initMass - 0.40f && postBurnMass >= rpg.cartridge.dryMassKg - 1e-4f,
			  "RPG-7 propellant mass must deplete down to dry mass during burn phase" );
		need( postBurnSpeed > initSpeed + 80.0f,
			  "RPG-7 sustainer thrust must accelerate rocket above launch speed" );
		eng.resetSimulation();

		// Guided Missile ATGM: 3D Proportional Navigation intercepts laterally moving target!
		const FirearmSpec atgm = makeFirearmPreset( FirearmPresetId::GuidedMissileATGM );
		WeaponRuntimeState gSt{};
		gSt.ammoInMagazine = 1u;
		GuidedTargetState tgt{};
		tgt.targetId = 42u;
		tgt.posM = simd_float3{ 350.0f, 0.0f, 15.0f };
		tgt.velMps = simd_float3{ 0.0f, 22.0f, 0.0f };
		tgt.active = true;
		need( eng.setGuidedTarget( tgt ), "Failed registering guided target" );
		(void)eng.triggerWeapon( atgm, gSt, simd_float3{ 0.0f, 0.0f, 15.0f }, simd_float3{ 1.0f, 0.0f, 0.0f },
								 nullptr, 42u );
		float minDist = 1.0e9f;
		for ( int s = 0; s < 400; ++s ) {
			const float dt = 0.01f;
			tgt.posM += tgt.velMps * dt;
			(void)eng.setGuidedTarget( tgt );
			eng.step( dt );
			if ( eng.activeProjectileCount() > 0u ) {
				const auto& mp = eng.activeProjectiles()[0];
				const float d = simd_length( simd_float3{ mp.posX, mp.posY, mp.posZ } - tgt.posM );
				minDist = std::min( minDist, d );
			}
		}
		need( minDist < 4.0f, "ATGM Proportional Navigation must intercept moving target (minDist=" +
								  std::to_string( minDist ) + ")" );
		eng.clearTargets();
		eng.resetSimulation();

		// Mach-7 Railgun Zero-Tunneling Swept CCD against a thin 10 mm steel plate!
		const FirearmSpec rail = makeFirearmPreset( FirearmPresetId::ElectromagneticRailgun );
		need( rail.cartridge.muzzleVelMps > 2350.0f &&
				  evalStagnationTempK( 288.15f, rail.cartridge.muzzleVelMps / 340.29f ) > 3000.0f,
			  "Railgun must launch at Mach 7+ with hypersonic stagnation shock heating" );
		BallisticColliderGpu thinPlate{};
		thinPlate.p0X = 100.0f;
		thinPlate.p0Y = 0.0f;
		thinPlate.p0Z = 1.5f;
		thinPlate.radiusOrHalfWidth = 5.0f;
		thinPlate.thicknessM = 0.010f; // 10 mm thin plate vs 40 m single-step travel!
		thinPlate.normalX = -1.0f;
		thinPlate.normalY = 0.0f;
		thinPlate.normalZ = 0.0f;
		thinPlate.shapeKind = kColliderPlaneSlab;
		thinPlate.colliderId = 777u;
		thinPlate.materialKind = kMatRolledHomogeneousArmor;
		need( eng.addCollider( thinPlate ), "Failed adding thin railgun target plate" );

		WeaponRuntimeState railSt{};
		railSt.ammoInMagazine = 5u;
		(void)eng.triggerWeapon( rail, railSt, simd_float3{ 0.0f, 0.0f, 1.5f },
								 simd_float3{ 1.0f, 0.0f, 0.0f } );
		bool caughtThinPlateHit = false;
		for ( int s = 0; s < 6; ++s ) {
			eng.step( 1.0f / 60.0f );
			for ( const auto& imp : eng.lastStepImpacts() ) {
				if ( imp.colliderId == 777u ) {
					caughtThinPlateHit = true;
					need( imp.penetrated && imp.exitSpeedMps > 1500.0f &&
							  std::fabs( imp.hitPosM.x - 100.0f ) < 0.05f,
						  "Mach-7 railgun must accurately hit & perforate 10 mm steel plate" );
				}
			}
		}
		need( caughtThinPlateHit, "Swept CCD failed (tunneled!) on Mach-7 railgun vs 10 mm steel plate" );

		// Directed-Energy Laser: clear air vs heavy rain Beer-Lambert atmospheric attenuation.
		const FirearmSpec laser = makeFirearmPreset( FirearmPresetId::DirectedEnergyLaser );
		const auto dryHit = eng.fireDirectedEnergyBeam( laser, simd_float3{ 0, 0, 1.5f },
														simd_float3{ 1, 0, 0 }, 500.0f, &bus );
		need( dryHit.hit && dryHit.colliderId == 777u && dryHit.deliveredFluenceJm2 > 1.0e6f &&
				  dryHit.ablationDepthMm > 0.0f,
			  "Directed-energy laser must hit and ablate target plate" );

		auto heavyRainCb = []( void*, simd_float3, ThermalSample& out ) noexcept -> bool {
			out.temperatureK = 288.15f;
			out.relativeHumidity01 = 1.0f;
			out.rainRateMmHr = 30.0f;
			return true;
		};
		const auto hRain = bus.thermalPhase().registerProducer( heavyRainCb, nullptr );
		const auto rainHit = eng.fireDirectedEnergyBeam( laser, simd_float3{ 0, 0, 1.5f },
														 simd_float3{ 1, 0, 0 }, 500.0f, &bus );
		need( rainHit.hit && rainHit.atmosphericTransmittance01 < dryHit.atmosphericTransmittance01 * 0.5f &&
				  rainHit.deliveredFluenceJm2 < dryHit.deliveredFluenceJm2 * 0.5f,
			  "Heavy rain must strongly attenuate directed-energy laser fluence" );
		(void)bus.thermalPhase().unregisterProducer( hRain );
		eng.clearColliders();
		eng.resetSimulation();
	}

	std::printf( "[PASS] Suite 1: All-era firearms (bows, wet/dry flintlock, acoustic Mach crack, shotgun "
				 "chokes, HMG heating/cook-off, mortar/Coriolis, RPG/ATGM PN, Mach-7 swept CCD, laser)\n" );
}

// ============================================================================
// Suite 2: 6-DOF External Ballistics (G7 vs G1 Drag, Wind Drift, Miller Sg & Tumble)
// ============================================================================
void testSuite2ExternalBallistics6Dof() {
	const std::filesystem::path root = resolveOrraRoot();
	ConfigRegistry reg( root );
	const BallisticsAndFirearmsConfig& cfg = *BallisticsAndFirearmsConfig::loadDefaultConfig( reg ).value();

	// 2A. G7 vs G1 Mach drag deceleration & air density altitude scaling.
	const float rhoSea = evalAirDensityKgM3( 0.0f, 288.15f, 0.5f, 101325.0f );
	const float rhoHigh = evalAirDensityKgM3( 3000.0f, 268.65f, 0.3f, 101325.0f );
	need( rhoSea > 1.18f && rhoSea < 1.25f && rhoHigh < rhoSea * 0.80f,
		  "ISA air density must decrease realistically with altitude" );

	BallisticsEngine eng( cfg );
	ProjectileStateGpu pG1{}, pG7{};
	pG1.velX = pG7.velX = 820.0f;
	pG1.massKg = pG7.massKg = 0.01134f;
	pG1.diameterM = pG7.diameterM = 0.00782f;
	pG1.ballisticCoeffKgM2 = pG7.ballisticCoeffKgM2 = 175.0f;
	pG1.packedMeta = packProjectileMeta( kAmmoFMJ, kDragModelG1, kWeaponBoltAction, kProjFlagActive );
	pG7.packedMeta = packProjectileMeta( kAmmoFMJ, kDragModelG7, kWeaponBoltAction, kProjFlagActive );
	BallisticsEngine::ProjectileAux aux{};
	aux.stabilitySg = 2.2f;
	(void)eng.spawnProjectile( pG1, aux );
	(void)eng.spawnProjectile( pG7, aux );

	for ( int s = 0; s < 96; ++s ) {
		eng.step( 1.0f / 120.0f );
	}
	const float vG1 = eng.activeProjectiles()[0].velX;
	const float vG7 = eng.activeProjectiles()[1].velX;
	need( vG7 > vG1 + 40.0f && vG7 < 820.0f && vG1 < 750.0f,
		  "G7 boat-tail drag model must retain strictly higher supersonic velocity than G1" );

	// 2B. Crosswind drift via PhysicalFieldBus::VelocityAndPressurePort matching Lag-Time physics.
	PhysicalFieldBus bus;
	PhysicalFieldBusConfig busCfg{};
	bus.initialize( busCfg );
	auto crosswindCb = []( void*, simd_float3, VelocityPressureSample& out ) noexcept -> bool {
		out.velX = 0.0f;
		out.velY = 12.0f; // +12 m/s crosswind
		out.velZ = 0.0f;
		out.densityKgM3 = 1.225f;
		out.temperatureK = 288.15f;
		out.mediumFlags = kMediumGas;
		return true;
	};
	const auto hWind = bus.velocityPressure().registerProducer( crosswindCb, nullptr );

	BallisticsAndFirearmsConfig noCorCfg = cfg;
	noCorCfg.enableCoriolis = false;
	BallisticsEngine engCalm( noCorCfg );
	BallisticsEngine engWind( noCorCfg );
	(void)engCalm.spawnProjectile( pG7, aux );
	(void)engWind.spawnProjectile( pG7, aux );
	for ( int s = 0; s < 96; ++s ) {
		engCalm.step( 1.0f / 120.0f, nullptr );
		engWind.step( 1.0f / 120.0f, &bus );
	}
	const float windDriftY = engWind.activeProjectiles()[0].posY - engCalm.activeProjectiles()[0].posY;
	const float rangeX = engWind.activeProjectiles()[0].posX;
	const float lagTimeDriftOracle = 12.0f * ( 0.80f - rangeX / 820.0f );
	need( windDriftY > 1.0f && std::fabs( windDriftY - lagTimeDriftOracle ) / lagTimeDriftOracle < 0.25f,
		  "Crosswind drift must closely match analytical Lag-Time rule" );
	(void)bus.velocityPressure().unregisterProducer( hWind );

	// 2C. Miller Gyroscopic Stability Sg, Spin Drift & Destabilized Tumbling Yaw Drag Spike.
	const float sgStable =
		evalMillerGyroStabilitySg( 0.01134f, 0.00782f, 0.0315f, 0.254f, 795.0f, 288.15f, 101325.0f );
	const float sgUnstable =
		evalMillerGyroStabilitySg( 0.01134f, 0.00782f, 0.0315f, 0.650f, 795.0f, 288.15f, 101325.0f );
	need( sgStable > 1.5f && sgUnstable < 1.0f,
		  "1:10 twist .308 must be gyroscopically stable (Sg>1.5) while slow twist destabilizes (Sg<1.0)" );

	const float spinDrift = evalSpinDriftMeters( sgStable, 1.0f, 1.0f );
	need( spinDrift > 0.05f && spinDrift < 0.25f, "Litz 1-second spin drift must be ~0.10-0.15 m right" );

	engCalm.resetSimulation();
	ProjectileStateGpu stableP = pG7;
	stableP.spinRateRadPerS = ( kBalTwoPi * 820.0f ) / 0.254f;
	ProjectileStateGpu tumbleP = pG7;
	tumbleP.yawDeg = 12.0f;
	tumbleP.packedMeta =
		packProjectileMeta( kAmmoFMJ, kDragModelG7, kWeaponBoltAction, kProjFlagActive | kProjFlagTumbling );
	BallisticsEngine::ProjectileAux stableAux = aux;
	stableAux.stabilitySg = sgStable;
	BallisticsEngine::ProjectileAux tumbleAux = aux;
	tumbleAux.stabilitySg = sgUnstable;
	(void)engCalm.spawnProjectile( stableP, stableAux );
	(void)engCalm.spawnProjectile( tumbleP, tumbleAux );
	for ( int s = 0; s < 72; ++s ) {
		engCalm.step( 1.0f / 120.0f );
	}
	const float vStab = engCalm.activeProjectiles()[0].velX;
	const float vTumb = engCalm.activeProjectiles()[1].velX;
	need( vStab > vTumb + 120.0f && engCalm.activeProjectiles()[1].yawDeg > 60.0f,
		  "Destabilized tumbling projectile must suffer severe yaw drag velocity loss" );

	std::printf( "[PASS] Suite 2: 6-DOF External Ballistics (G7=%.1f vs G1=%.1f m/s, wind drift=%.2fm vs "
				 "oracle=%.2fm, Sg=%.2f vs %.2f, tumble loss=%.1f m/s)\n",
				 vG7, vG1, windDriftY, lagTimeDriftOracle, sgStable, sgUnstable, vStab - vTumb );
}

// ============================================================================
// Suite 3: Terminal Ballistics (Stratified Penetration, Ricochet, Spall & Blood)
// ============================================================================
void testSuite3TerminalBallistics() {
	const std::filesystem::path root = resolveOrraRoot();
	ConfigRegistry reg( root );
	const BallisticsAndFirearmsConfig& cfg = *BallisticsAndFirearmsConfig::loadDefaultConfig( reg ).value();

	// 3A. Stratified Steel + Oak + Reinforced Concrete penetration vs stopping + backface spall cone.
	const std::array<ArmorLayerSpec, 3> compositeWall{
		makeMaterialArmorLayer( kMatRolledHomogeneousArmor, 0.010f ),
		makeMaterialArmorLayer( kMatWoodHardOak, 0.050f ),
		makeMaterialArmorLayer( kMatConcreteReinforced, 0.080f ),
	};

	const FirearmSpec carbine = makeFirearmPreset( FirearmPresetId::Carbine556 );
	ProjectileStateGpu ap556{};
	ap556.massKg = carbine.cartridge.massKg;
	ap556.diameterM = carbine.cartridge.diameterM;
	ap556.packedMeta = packProjectileMeta( kAmmoAP, kDragModelG7, kWeaponFullAutoRifle, kProjFlagActive );
	ap556.projectileId = 101u;

	std::array<ProjectileStateGpu, 16> spallBuf{};
	uint32_t nextId = 5000u;
	const auto penAp = evaluateStratifiedPenetration(
		ap556, simd_float3{ 10, 0, 1.5f }, simd_float3{ 915.0f, 0, 0 }, simd_float3{ -1, 0, 0 }, compositeWall,
		cfg, spallBuf, nextId, carbine.cartridge.armorPenetrationFactor, 0.0f );
	need( penAp.penetratedAllLayers && penAp.layersPenetrated == 3u && penAp.exitSpeedMps > 150.0f &&
			  penAp.spallCount >= 2u,
		  "5.56 AP must penetrate 10mm RHA + 50mm Oak + 80mm Concrete and generate backface spall" );

	const FirearmSpec p9 = makeFirearmPreset( FirearmPresetId::Pistol9mmSupersonic );
	ProjectileStateGpu fmj9{};
	fmj9.massKg = p9.cartridge.massKg;
	fmj9.diameterM = p9.cartridge.diameterM;
	fmj9.packedMeta = packProjectileMeta( kAmmoFMJ, kDragModelG1, kWeaponSemiAutoPistol, kProjFlagActive );
	fmj9.projectileId = 102u;
	const auto pen9 = evaluateStratifiedPenetration( fmj9, simd_float3{ 10, 0, 1.5f },
													 simd_float3{ 375.0f, 0, 0 }, simd_float3{ -1, 0, 0 },
													 compositeWall, cfg, spallBuf, nextId, 1.0f, 0.0f );
	need( !pen9.penetratedAllLayers && pen9.layersPenetrated == 0u && pen9.exitSpeedMps == 0.0f,
		  "9mm FMJ must stop in the 10mm RHA outer steel layer" );

	// 3B. Direct StratifiedInterior.h bridge (Masonry Wall 4-stratum profile -> ArmorLayerSpec).
	const auto masonryProf = engine::materials::frontier::makeMasonryWallStratifiedProfile( 0.0f );
	std::array<ArmorLayerSpec, 4> masonryLayers{};
	const uint32_t mCount = makeArmorLayersFromStratifiedProfile( masonryProf, 0.22f, masonryLayers );
	need( mCount == 4u && masonryLayers[3].acousticImpedanceMRayl > masonryLayers[0].acousticImpedanceMRayl,
		  "StratifiedInterior.h bridge must translate all 4 masonry strata into ArmorLayerSpec" );
	const auto penMasonry = evaluateStratifiedPenetration(
		ap556, simd_float3{ 10, 0, 1.5f }, simd_float3{ 915.0f, 0, 0 }, simd_float3{ -1, 0, 0 },
		std::span<const ArmorLayerSpec>( masonryLayers.data(), mCount ), cfg, spallBuf, nextId, 1.45f, 0.0f );
	need( penMasonry.energyDepositedJ > 100.0f && penMasonry.totalThicknessTraversedM > 0.05f,
		  "StratifiedInterior masonry penetration must consume realistic ballistic energy" );

	// 3C. Birkhoff / Hutchings obliquity ricochet on steel and water skipping vs steep impact.
	const float ang6 = 6.0f * kBalDegToRad;
	const simd_float3 grazingVel{ 400.0f * std::cos( ang6 ), 0.0f, -400.0f * std::sin( ang6 ) };
	const auto ricSteel = evaluateRicochet( grazingVel, simd_float3{ 0, 0, 1 }, kMatMildSteel, kAmmoFMJ, 17u );
	need( ricSteel.ricocheted && ricSteel.reflectedVelMps.z > 0.0f && ricSteel.retainedSpeedFrac > 0.35f &&
			  ricSteel.retainedSpeedFrac < 0.95f,
		  "Grazing 6-deg steel impact must ricochet upward with energy loss" );

	const float ang5 = 5.0f * kBalDegToRad;
	const simd_float3 waterSkipVel{ 350.0f * std::cos( ang5 ), 0.0f, -350.0f * std::sin( ang5 ) };
	const auto ricWater =
		evaluateRicochet( waterSkipVel, simd_float3{ 0, 0, 1 }, kMatWater, kAmmoRoundBallLead, 19u );
	need( ricWater.ricocheted && ricWater.reflectedVelMps.z > 0.0f,
		  "Shallow 5-deg lead ball must skip off water via Birkhoff/Hutchings hydrodynamic lift" );

	const auto steepSteel = evaluateRicochet( simd_float3{ 60.0f, 0.0f, -395.0f }, simd_float3{ 0, 0, 1 },
											  kMatMildSteel, kAmmoFMJ, 21u );
	need( !steepSteel.ricocheted, "Steep near-normal steel impact must not ricochet" );

	// 3D. Biological wound cavity (Hollow-Point vs FMJ) & arterial blood deposit emission into
	// PhysicalFieldBus.
	PhysicalFieldBus bus;
	PhysicalFieldBusConfig busCfg{};
	bus.initialize( busCfg );
	bus.beginFrame();

	ProjectileStateGpu hp9 = fmj9;
	hp9.packedMeta =
		packProjectileMeta( kAmmoHollowPoint, kDragModelG1, kWeaponSemiAutoPistol, kProjFlagActive );

	const auto wFmj = evaluateBiologicalWoundAndEmitBlood(
		fmj9, simd_float3{ 5, 0, 1.3f }, simd_float3{ 375.0f, 0, 0 }, 0.25f, true, &bus, cfg );
	const auto wHp = evaluateBiologicalWoundAndEmitBlood(
		hp9, simd_float3{ 5, 0, 1.3f }, simd_float3{ 375.0f, 0, 0 }, 0.25f, false, &bus, cfg );
	need( wHp.permanentCavityRadiusM > wFmj.permanentCavityRadiusM * 1.4f &&
			  wHp.energyDepositedJ > wFmj.energyDepositedJ,
		  "Hollow-point expansion must dump more energy and create larger permanent wound cavity than FMJ" );
	need( wFmj.bloodDepositsEmitted == 2u && wHp.bloodDepositsEmitted == 1u && wFmj.dropletWeberNumber > 50.0f,
		  "Through-and-through FMJ must emit entrance+exit blood deposits; expanding HP emits entrance "
		  "back-spatter" );

	const auto deposits = bus.surfaceLiquid().drainSurfaceDeposits();
	need( deposits.size() == 3u, "Expected 3 total blood SurfaceDepositEventGpu entries in PhysicalFieldBus" );
	need( unpackDepositSpeciesId( deposits[0].speciesAndFlags ) == kLiquidSpeciesArterialBlood &&
			  unpackDepositSourceKind( deposits[0].speciesAndFlags ) == kDepositSourceWound &&
			  unpackDepositSpeciesId( deposits[2].speciesAndFlags ) == kLiquidSpeciesVenousBlood,
		  "Blood deposits must preserve ArterialBlood/VenousBlood species IDs and kDepositSourceWound" );

	std::printf(
		"[PASS] Suite 3: Terminal Ballistics (5.56 AP exit=%.1f m/s + %u spall, 9mm stopped, "
		"StratifiedInterior 4-layer bridge, steel/water ricochet, HP vs FMJ wound & %zu blood deposits)\n",
		penAp.exitSpeedMps, penAp.spallCount, deposits.size() );
}

// ============================================================================
// Suite 4: Multi-Regime Explosions, Kingery-Bulmash, Gurney/Mott & Cook-Off
// ============================================================================
void testSuite4ExplosionsFragmentationAndCookoff() {
	const std::filesystem::path root = resolveOrraRoot();
	ConfigRegistry reg( root );
	const BallisticsAndFirearmsConfig& balCfg = *BallisticsAndFirearmsConfig::loadDefaultConfig( reg ).value();
	const ExplosionsAndFragmentationConfig& expCfg =
		*ExplosionsAndFragmentationConfig::loadDefaultConfig( reg ).value();

	// 4A. Hopkinson-Cranz / Kingery-Bulmash TNT benchmark + Rankine-Hugoniot + Friedlander integral oracle.
	ExplosionEventGpu tnt1kg{};
	tnt1kg.chargeMassKg = 1.0f;
	tnt1kg.heightOrDepthM = 20.0f; // Free-air (no ground Mach stem)
	tnt1kg.ambientPressurePa = kExpStdAtmPa;
	tnt1kg.regimeId = kExplosiveTNT;

	auto sampleAt = [&]( float distM, float tSec = 0.0f ) -> BlastSampleGpu {
		BlastQueryPointGpu q{};
		q.posX = distM;
		q.queryTimeSec = tSec;
		return evalExplosionBlastAtPoint( tnt1kg, q, 340.29f );
	};
	const BlastSampleGpu b1 = sampleAt( 1.0f );
	const BlastSampleGpu b2 = sampleAt( 2.0f );
	const BlastSampleGpu b5 = sampleAt( 5.0f );
	const BlastSampleGpu b10 = sampleAt( 10.0f );
	need( b1.incidentOverpressurePa > 8.5e5f && b1.incidentOverpressurePa < 1.1e6f,
		  "1 kg TNT free-air @ Z=1 m/kg^(1/3) must match Kingery-Bulmash spherical (~935 kPa)" );
	need( b2.incidentOverpressurePa > 1.7e5f && b2.incidentOverpressurePa < 2.3e5f,
		  "1 kg TNT free-air @ Z=2 m/kg^(1/3) must match Kingery-Bulmash spherical (~195 kPa)" );
	need( b5.incidentOverpressurePa > 2.6e4f && b5.incidentOverpressurePa < 3.6e4f,
		  "1 kg TNT free-air @ Z=5 m/kg^(1/3) must match Kingery-Bulmash spherical (~31.3 kPa)" );
	need( b1.incidentOverpressurePa > b2.incidentOverpressurePa &&
			  b2.incidentOverpressurePa > b5.incidentOverpressurePa &&
			  b5.incidentOverpressurePa > b10.incidentOverpressurePa,
		  "Overpressure must decrease monotonically with scaled distance Z" );

	// Hemispherical surface-burst TNT benchmark (ARBRL-TR-02555 Table 2, heightOrDepthM = 0).
	ExplosionEventGpu tnt1kgSurf = tnt1kg;
	tnt1kgSurf.heightOrDepthM = 0.0f;
	auto sampleSurfAt = [&]( float distM ) -> BlastSampleGpu {
		BlastQueryPointGpu q{};
		q.posX = distM;
		return evalExplosionBlastAtPoint( tnt1kgSurf, q, 340.29f );
	};
	const BlastSampleGpu s1 = sampleSurfAt( 1.0f );
	const BlastSampleGpu s2 = sampleSurfAt( 2.0f );
	const BlastSampleGpu s5 = sampleSurfAt( 5.0f );
	need( s1.incidentOverpressurePa > 1.15e6f && s1.incidentOverpressurePa < 1.55e6f,
		  "1 kg TNT surface burst @ Z=1 m/kg^(1/3) must match Kingery-Bulmash hemispherical (~1,354 kPa)" );
	need( s2.incidentOverpressurePa > 2.4e5f && s2.incidentOverpressurePa < 3.3e5f,
		  "1 kg TNT surface burst @ Z=2 m/kg^(1/3) must match Kingery-Bulmash hemispherical (~284 kPa)" );
	need( s5.incidentOverpressurePa > 3.6e4f && s5.incidentOverpressurePa < 5.0e4f,
		  "1 kg TNT surface burst @ Z=5 m/kg^(1/3) must match Kingery-Bulmash hemispherical (~43.2 kPa)" );
	need( s5.incidentOverpressurePa > b5.incidentOverpressurePa * 1.25f,
		  "Hemispherical surface burst must significantly exceed spherical free-air overpressure at Z=5" );
	need( b1.reflectedOverpressurePa > 4.0f * b1.incidentOverpressurePa &&
			  b10.reflectedOverpressurePa > 2.0f * b10.incidentOverpressurePa,
		  "Rankine-Hugoniot reflected overpressure must exceed 2x acoustic limit and 4x in strong shock" );

	// Numerical Riemann integration of Friedlander waveform over [t_a, t_a + t_+] must match exact
	// specificImpulsePaS!
	constexpr int kIntSteps = 1000;
	const float dtInt = b2.positivePhaseDurationSec / static_cast<float>( kIntSteps );
	double numImpulse = 0.0;
	for ( int k = 0; k < kIntSteps; ++k ) {
		const float tMid = b2.arrivalTimeSec + ( static_cast<float>( k ) + 0.5f ) * dtInt;
		numImpulse += static_cast<double>( sampleAt( 2.0f, tMid ).instantaneousOverpressurePa ) * dtInt;
	}
	const double impRelErr =
		std::fabs( numImpulse - static_cast<double>( b2.specificImpulsePaS ) ) / b2.specificImpulsePaS;
	need( impRelErr < 0.01,
		  "Numerical Friedlander integral must match analytical specificImpulsePaS within 1%" );

	// 4B. Multi-regime differentiation: TNT vs Black Powder vs Thermobaric vs Flashbang vs Underwater vs HEAT.
	auto evalRegimeAt4m = []( ExplosiveRegime r, float massKg, float depthM ) -> BlastSampleGpu {
		ExplosionEventGpu ev{};
		ev.chargeMassKg = massKg;
		ev.heightOrDepthM = depthM;
		ev.ambientPressurePa = kExpStdAtmPa;
		ev.regimeId = r;
		BlastQueryPointGpu q{};
		q.posX = 4.0f;
		return evalExplosionBlastAtPoint( ev, q, 340.29f );
	};
	const BlastSampleGpu sTnt = evalRegimeAt4m( kExplosiveTNT, 2.0f, 15.0f );
	const BlastSampleGpu sBp = evalRegimeAt4m( kExplosiveBlackPowder, 2.0f, 15.0f );
	const BlastSampleGpu sFae = evalRegimeAt4m( kExplosiveThermobaricFAE, 2.0f, 15.0f );
	const BlastSampleGpu sFlash = evalRegimeAt4m( kExplosiveStunFlashbang, 0.15f, 1.0f );
	const BlastSampleGpu sUw = evalRegimeAt4m( kExplosiveUnderwaterDepthCharge, 10.0f, 15.0f );

	need( sBp.incidentOverpressurePa < sTnt.incidentOverpressurePa * 0.5f &&
			  sBp.positivePhaseDurationSec > sTnt.positivePhaseDurationSec * 1.5f,
		  "Black powder deflagration must have lower peak pressure & longer positive push than TNT" );
	need(
		sFae.positivePhaseDurationSec > sTnt.positivePhaseDurationSec * 2.0f &&
			sFae.specificImpulsePaS > sTnt.specificImpulsePaS * 1.6f &&
			sFae.vacuumSuctionPa > sTnt.vacuumSuctionPa * 2.0f &&
			sFae.thermalFluxWm2 > sTnt.thermalFluxWm2 * 2.5f,
		"Thermobaric FAE must deliver longer positive phase, higher impulse, stronger vacuum & thermal flux" );
	need( sFlash.soundSplDb > 160.0f && sFlash.incidentOverpressurePa < 15000.0f,
		  "Stun/Flashbang must deliver high SPL with non-lethal overpressure" );
	need(
		sUw.incidentOverpressurePa > 1.0e7f && sUw.bubblePeriodSec > 0.20f &&
			( sUw.sampleFlags & kExpFlagUnderwater ) != 0u,
		"Underwater depth charge must deliver Cole shock overpressure (>10 MPa) & Willis bubble oscillation" );

	// 4C. Gurney velocity + Mott (1947) 2,000-fragment distribution mass conservation & skewness!
	BallisticsEngine bal( balCfg );
	ExplosionEngine expEng( expCfg );
	PhysicalFieldBus bus;
	PhysicalFieldBusConfig busCfg{};
	bus.initialize( busCfg );
	bus.beginFrame();
	expEng.attachToFieldBus( bus );

	DetonationDesc fragBomb{};
	fragBomb.posM = simd_float3{ 0.0f, 0.0f, 1.5f };
	fragBomb.regime = kExplosiveC4Rdx;
	fragBomb.casingGeometry = kCasingCylindricalShell;
	fragBomb.craterMedium = kCraterLooseSoil;
	fragBomb.chargeMassKg = 1.5f;
	fragBomb.casingMassKg = 3.0f;
	fragBomb.requestedFragmentCount = 2000u;
	fragBomb.deterministicSeed = 424242u;

	const DetonationResult fragRes = expEng.detonate( fragBomb, &bal, &bus );
	const float gurneyOracle = 2830.0f * std::sqrt( 0.5f / ( 1.0f + 0.5f * 0.5f ) );
	need( std::fabs( fragRes.gurneyVelocityMps - gurneyOracle ) < 0.5f,
		  "Gurney velocity must match closed-form cylindrical formula" );
	need( fragRes.fragmentsSpawned == 2000u && bal.activeProjectileCount() == 2000u,
		  "Mott fragmentation must spawn all 2,000 physical shrapnel projectiles into BallisticsEngine" );
	const float massConsErr = std::fabs( fragRes.totalSpawnedFragmentMassKg - 3.0f ) / 3.0f;
	need( massConsErr < 1.0e-4f, "Mott shrapnel mass sum must strictly conserve total casing mass" );

	// Verify Mott (1947) right-skewed exponential sqrt(m) law: median / mean ~ (ln 2)^2 / 2 = 0.240.
	std::vector<float> fragMasses;
	fragMasses.reserve( 2000u );
	for ( const auto& p : bal.activeProjectiles() ) {
		fragMasses.push_back( p.massKg );
	}
	std::sort( fragMasses.begin(), fragMasses.end() );
	const float medianMass = fragMasses[fragMasses.size() / 2u];
	const float meanMass = fragRes.totalSpawnedFragmentMassKg / 2000.0f;
	const float medToMean = medianMass / meanMass;
	need( medToMean > 0.18f && medToMean < 0.32f,
		  "Mott fragment mass distribution median/mean must match theoretical (ln 2)^2 / 2 (~0.240)" );

	// Cratering contrast: Soil vs Reinforced Concrete.
	ExplosionEventGpu evSoil{}, evConc{};
	evSoil.chargeMassKg = evConc.chargeMassKg = 10.0f;
	evSoil.regimeId = evConc.regimeId = kExplosiveTNT;
	evSoil.craterMedium = kCraterLooseSoil;
	evConc.craterMedium = kCraterReinforcedConcrete;
	const CraterResult cSoil = evalExplosionCrater( evSoil );
	const CraterResult cConc = evalExplosionCrater( evConc );
	need( cSoil.apparentRadiusM > cConc.apparentRadiusM * 2.0f &&
			  cSoil.apparentDepthM > cConc.apparentDepthM * 2.0f,
		  "Loose soil crater must be strictly wider & deeper than reinforced concrete crater" );

	// HEAT shaped-charge spawns hypervelocity Munroe jet; White Phosphorus spawns incendiary fragments.
	bal.resetSimulation();
	DetonationDesc heatDesc{};
	heatDesc.posM = simd_float3{ 0, 0, 1.5f };
	heatDesc.dir = simd_float3{ 1, 0, 0 };
	heatDesc.regime = kExplosiveHeatShapedCharge;
	heatDesc.casingGeometry = kCasingBareCharge;
	heatDesc.chargeMassKg = 1.2f;
	const auto heatRes = expEng.detonate( heatDesc, &bal, &bus );
	need( heatRes.heatJetSpawned && bal.activeProjectileCount() == 1u &&
			  bal.activeProjectiles()[0].velX > 8000.0f,
		  "HEAT shaped charge must spawn hypervelocity Munroe copper jet (>8,000 m/s)" );

	// 4D. Sympathetic Detonation + Flammable Oil-Slick Ignition + Delayed Thermal Cook-Off Chain!
	bal.resetSimulation();
	expEng.resetSimulation();
	expEng.clearHazards();
	bus.beginFrame();

	auto oilPoolCb = []( void*, simd_float3 pos, SurfaceLiquidSample& out ) noexcept -> bool {
		if ( simd_length( pos ) < 1.0f ) {
			out.filmThicknessMm = 4.0f;
			out.poreSaturation01 = 0.8f;
			out.primarySpeciesId = kLiquidSpeciesLampOil;
			out.surfaceFlags = kSurfFlagFlammableOil;
			return true;
		}
		return false;
	};
	const auto hOil = bus.surfaceLiquid().registerProducer( oilPoolCb, nullptr );

	// Hazard 1: Nearby ordnance shell at (-1.5, 0, 0) -> triggers IMMEDIATE sympathetic shock detonation!
	SecondaryExplosiveHazard ord{};
	ord.hazardId = 1u;
	ord.kind = SecondaryHazardKind::OrdnanceShell;
	ord.regime = kExplosiveTNT;
	ord.posM = simd_float3{ -1.5f, 0.0f, 0.0f };
	ord.chargeMassKg = 1.5f;
	ord.casingMassKg = 2.0f;
	ord.fragmentCount = 64u;
	ord.sympatheticOverpressurePa = 350000.0f;
	need( expEng.registerHazard( ord ), "Failed registering sympathetic ordnance hazard" );

	// Hazard 2: Ammo cache at (+3.5, 0, 0) -> below shock threshold, heated past cook-off -> delayed cook-off!
	SecondaryExplosiveHazard ammo{};
	ammo.hazardId = 2u;
	ammo.kind = SecondaryHazardKind::AmmoCache;
	ammo.regime = kExplosiveTNT;
	ammo.posM = simd_float3{ 3.5f, 0.0f, 0.0f };
	ammo.chargeMassKg = 2.0f;
	ammo.casingMassKg = 1.5f;
	ammo.fragmentCount = 64u;
	ammo.thermalMassJPerK = 600.0f;
	ammo.surfaceAreaM2 = 1.0f;
	ammo.sympatheticOverpressurePa = 450000.0f;
	ammo.cookoffTempK = 495.0f;
	ammo.cookoffDelaySec = 0.15f;
	need( expEng.registerHazard( ammo ), "Failed registering ammo cook-off hazard" );

	DetonationDesc primaryFae{};
	primaryFae.posM = simd_float3{ 0.0f, 0.0f, 0.0f };
	primaryFae.regime = kExplosiveThermobaricFAE;
	primaryFae.casingGeometry = kCasingBareCharge;
	primaryFae.chargeMassKg = 5.0f;
	primaryFae.deterministicSeed = 777u;

	const DetonationResult chainRes = expEng.detonate( primaryFae, &bal, &bus );
	need( chainRes.fuelSlickIgnited && chainRes.hazardsTriggeredImmediate == 1u &&
			  chainRes.hazardsScheduledCookoff == 1u && chainRes.illuminantFlashPushed,
		  "Primary FAE must ignite oil slick, sympathetically detonate ordnance, and schedule ammo cook-off" );
	need( expEng.totalDetonations() == 3u,
		  "Expected 3 immediate detonations (Primary FAE + Oil Slick + Sympathetic Ordnance)" );

	// Verify live blast thermal & overpressure fields sample through PhysicalFieldBus!
	const ThermalSample thLive = bus.thermalPhase().sampleThermal( simd_float3{ 4.0f, 0.0f, 0.0f } );
	need( thLive.heatFluxWm2 > 20000.0f && ( thLive.thermalFlags & kThermalIgniting ) != 0u,
		  "PhysicalFieldBus::ThermalAndPhasePort must report live igniting fireball heat flux" );

	// Step past the 0.15 s thermal cook-off timer -> Ammo Cache cooks off!
	for ( int s = 0; s < 25; ++s ) {
		expEng.step( 0.01f, &bal, &bus );
	}
	need( expEng.totalDetonations() == 4u && expEng.totalSecondaryCookoffs() == 2u,
		  "Delayed thermal ammo cook-off must fire after countdown (totalDetonations==4)" );
	need( bus.velocityPressure().pressureImpulsePublishedCount() >= 8u &&
			  bus.surfaceLiquid().surfaceDepositPublishedCount() >= 1u,
		  "Explosion chain must publish pressure impulses and burning oil deposits to PhysicalFieldBus" );

	(void)bus.surfaceLiquid().unregisterProducer( hOil );
	expEng.detachFromFieldBus( bus );

	std::printf( "[PASS] Suite 4: Explosions & Fragmentation (TNT Z=1 P=%.1f kPa, Friedlander err=%.2e, "
				 "Gurney=%.1f m/s, Mott mass err=%.2e med/mean=%.3f, 4-stage cook-off chain verified)\n",
				 b1.incidentOverpressurePa * 1e-3f, impRelErr, fragRes.gurneyVelocityMps, massConsErr,
				 medToMean );
}

// ============================================================================
// Suite 5: Live Apple Silicon Metal 3.1 GPU 10,000-Fragment Parity & Zero-Alloc Proof
// ============================================================================
void testSuite5GpuParityPerformanceAndZeroAlloc( id<MTLDevice> gpu ) {
	const std::filesystem::path root = resolveOrraRoot();

	id<MTLLibrary> libBal =
		compileMetalStrict31( gpu, root, "Engine/Combat/Ballistics/BallisticsAndFirearms.metal" );
	id<MTLLibrary> libExp =
		compileMetalStrict31( gpu, root, "Engine/Combat/Ballistics/ExplosionsAndFragmentation.metal" );

	constexpr uint32_t kFragCount = 10000u;
	constexpr uint32_t kBlastQueries = 2048u;

	BallisticsMetalGpuBatch balGpu;
	ExplosionsMetalGpuBatch expGpu;
	NSError* err = nil;
	need( balGpu.initialize( gpu, libBal, kFragCount, 4u, &err ), "BallisticsMetalGpuBatch init failed", err );
	need( expGpu.initialize( gpu, libExp, kFragCount, kBlastQueries, 8u, &err ),
		  "ExplosionsMetalGpuBatch init failed", err );

	// 5A. GPU 10,000-fragment Mott shrapnel generation == CPU parity!
	ShrapnelSpawnParamsGpu sp{};
	sp.originX = 0.0f;
	sp.originY = 0.0f;
	sp.originZ = 2.0f;
	sp.gurneyVelMps = 1789.85f;
	sp.dirX = 1.0f;
	sp.dirY = 0.0f;
	sp.dirZ = 0.0f;
	sp.coneHalfAngleRad = 0.55f; // Forward cone toward steel target wall
	sp.mottMuSqrtKg = evalMottScaleMuSqrtKg( 0.056f, 0.008f, 0.08f, 5.0f, kFragCount );
	sp.casingDensityKgM3 = 7850.0f;
	sp.speedSpreadFrac = 0.15f;
	sp.fragmentCount = kFragCount;
	sp.baseSeed = 9001u;
	sp.startProjectileId = 1u;
	sp.ammoAndFlags = static_cast<uint32_t>( kAmmoMottShrapnel );
	sp.massNormalizationScale = computeMottMassNormalizationScale( sp, 5.0f );

	std::vector<ProjectileStateGpu> gpuFrags( kFragCount );
	std::vector<ProjectileStateGpu> cpuFrags( kFragCount );
	double fragGenGpuMs = 0.0;
	need( expGpu.dispatchGenerateMottShrapnel( sp, gpuFrags, &fragGenGpuMs ),
		  "GPU generateMottShrapnelGpu dispatch failed" );

	float maxGenErr = 0.0f;
	for ( uint32_t i = 0u; i < kFragCount; ++i ) {
		cpuFrags[i] = buildMottShrapnelFragment( sp, i );
		const auto& g = gpuFrags[i];
		const auto& c = cpuFrags[i];
		need( std::isfinite( g.posX ) && std::isfinite( g.velX ) && std::isfinite( g.massKg ) &&
				  g.projectileId == c.projectileId && g.packedMeta == c.packedMeta,
			  "GPU Mott fragment non-finite or metadata mismatch" );
		maxGenErr = std::max( maxGenErr, relOrAbsErr( g.velX, c.velX ) );
		maxGenErr = std::max( maxGenErr, relOrAbsErr( g.velY, c.velY ) );
		maxGenErr = std::max( maxGenErr, relOrAbsErr( g.velZ, c.velZ ) );
		maxGenErr = std::max( maxGenErr, relOrAbsErr( g.massKg, c.massKg ) );
	}
	need( maxGenErr < 1.0e-4f, "GPU vs CPU Mott shrapnel parity error exceeded 1e-4" );

	// 5B. GPU 10,000-fragment 6-DOF ballistic step + swept CCD vs thin steel wall == CPU parity!
	BallisticColliderGpu wall{};
	wall.p0X = 25.0f;
	wall.p0Y = 0.0f;
	wall.p0Z = 2.0f;
	wall.radiusOrHalfWidth = 30.0f;
	wall.thicknessM = 0.012f;
	wall.normalX = -1.0f;
	wall.normalY = 0.0f;
	wall.normalZ = 0.0f;
	wall.shapeKind = kColliderPlaneSlab;
	wall.colliderId = 888u;
	wall.materialKind = kMatMildSteel;
	const std::array<BallisticColliderGpu, 1> cols{ wall };

	BallisticStepParamsGpu stepP{};
	stepP.dtSec = 1.0f / 120.0f;
	stepP.windY = 8.5f;
	stepP.projectileCount = kFragCount;
	stepP.colliderCount = 1u;
	stepP.stepFlags = kStepFlagEnableMagnus | kStepFlagEnableCoriolis | kStepFlagEnableSweptCcd;

	std::vector<ProjectileHitGpu> gpuHits( kFragCount );
	double totalStepGpuMs = 0.0;
	uint32_t gpuHitCount = 0u;
	uint32_t cpuHitCount = 0u;
	float maxStepErr = 0.0f;

	for ( int stepIdx = 0; stepIdx < 10; ++stepIdx ) {
		double stepMs = 0.0;
		need( balGpu.dispatchStep( gpuFrags, cols, stepP, gpuHits, &stepMs ),
			  "GPU stepBallisticsBatchGpu dispatch failed" );
		totalStepGpuMs += stepMs;

		for ( uint32_t i = 0u; i < kFragCount; ++i ) {
			if ( ( unpackProjFlags( cpuFrags[i].packedMeta ) & kProjFlagActive ) != 0u ) {
				float prevX = 0.0f, prevY = 0.0f, prevZ = 0.0f;
				const float prevVx = cpuFrags[i].velX;
				const float prevVy = cpuFrags[i].velY;
				const float prevVz = cpuFrags[i].velZ;
				stepProjectileRk2( cpuFrags[i], stepP, 0.0f, prevX, prevY, prevZ );
				float tHit = 2.0f, nx = 0.0f, ny = 0.0f, nz = 1.0f;
				const bool cHit =
					intersectSweptSegmentCollider( prevX, prevY, prevZ, cpuFrags[i].posX, cpuFrags[i].posY,
												   cpuFrags[i].posZ, wall, tHit, nx, ny, nz );
				if ( cHit ) {
					cpuFrags[i].posX = prevX + ( cpuFrags[i].posX - prevX ) * tHit;
					cpuFrags[i].posY = prevY + ( cpuFrags[i].posY - prevY ) * tHit;
					cpuFrags[i].posZ = prevZ + ( cpuFrags[i].posZ - prevZ ) * tHit;
					cpuFrags[i].velX = prevVx + ( cpuFrags[i].velX - prevVx ) * tHit;
					cpuFrags[i].velY = prevVy + ( cpuFrags[i].velY - prevVy ) * tHit;
					cpuFrags[i].velZ = prevVz + ( cpuFrags[i].velZ - prevVz ) * tHit;
					cpuFrags[i].packedMeta = setProjFlags(
						cpuFrags[i].packedMeta, unpackProjFlags( cpuFrags[i].packedMeta ) & ~kProjFlagActive );
					++cpuHitCount;
				}
			}
			if ( gpuHits[i].hitFlag != 0u ) {
				++gpuHitCount;
			}
			const auto& g = gpuFrags[i];
			const auto& c = cpuFrags[i];
			need( std::isfinite( g.posX ) && std::isfinite( g.posY ) && std::isfinite( g.posZ ) &&
					  std::isfinite( g.velX ) && std::isfinite( g.velY ) && std::isfinite( g.velZ ),
				  "GPU stepped fragment produced NaN/Inf" );
			maxStepErr = std::max( maxStepErr, relOrAbsErr( g.posX, c.posX ) );
			maxStepErr = std::max( maxStepErr, relOrAbsErr( g.posY, c.posY ) );
			maxStepErr = std::max( maxStepErr, relOrAbsErr( g.posZ, c.posZ ) );
			maxStepErr = std::max( maxStepErr, relOrAbsErr( g.velX, c.velX ) );
		}
	}
	need( maxStepErr < 1.0e-3f, "GPU vs CPU 10,000-fragment 10-step parity error exceeded 1e-3" );
	need( gpuHitCount > 1000u &&
			  std::abs( static_cast<int>( gpuHitCount ) - static_cast<int>( cpuHitCount ) ) <= 4,
		  "GPU vs CPU swept CCD wall impact count diverged" );

	// 5C. GPU 2,048-point multi-regime blast field == CPU parity!
	std::array<ExplosionEventGpu, 4> blastEvents{};
	blastEvents[0].chargeMassKg = 2.0f;
	blastEvents[0].regimeId = kExplosiveTNT;
	blastEvents[1].posX = 8.0f;
	blastEvents[1].chargeMassKg = 3.0f;
	blastEvents[1].regimeId = kExplosiveThermobaricFAE;
	blastEvents[2].posY = -6.0f;
	blastEvents[2].chargeMassKg = 5.0f;
	blastEvents[2].regimeId = kExplosiveBlackPowder;
	blastEvents[3].posZ = -12.0f;
	blastEvents[3].chargeMassKg = 10.0f;
	blastEvents[3].heightOrDepthM = 12.0f;
	blastEvents[3].regimeId = kExplosiveUnderwaterDepthCharge;

	std::vector<BlastQueryPointGpu> blastQueries( kBlastQueries );
	for ( uint32_t i = 0u; i < kBlastQueries; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( kBlastQueries );
		blastQueries[i].posX = -15.0f + 30.0f * t;
		blastQueries[i].posY = 2.0f + 10.0f * std::sin( t * 19.0f );
		blastQueries[i].posZ = 1.0f + 4.0f * std::cos( t * 11.0f );
		blastQueries[i].queryTimeSec = 0.005f + 0.03f * t;
		blastQueries[i].surfaceNormalX = -1.0f;
		blastQueries[i].queryFlags = 1u;
	}
	std::vector<BlastSampleGpu> gpuBlast( kBlastQueries );
	double blastGpuMs = 0.0;
	need( expGpu.dispatchEvaluateBlastField( blastEvents, blastQueries, 340.29f, gpuBlast, &blastGpuMs ),
		  "GPU evaluateBlastFieldBatchGpu dispatch failed" );
	float maxBlastErr = 0.0f;
	for ( uint32_t i = 0u; i < kBlastQueries; ++i ) {
		BlastSampleGpu cpuAcc{};
		cpuAcc.arrivalTimeSec = 1.0e9f;
		for ( const auto& ev : blastEvents ) {
			const BlastSampleGpu s = evalExplosionBlastAtPoint( ev, blastQueries[i], 340.29f );
			cpuAcc.incidentOverpressurePa += s.incidentOverpressurePa;
			cpuAcc.reflectedOverpressurePa += s.reflectedOverpressurePa;
			cpuAcc.specificImpulsePaS += s.specificImpulsePaS;
			cpuAcc.thermalFluxWm2 += s.thermalFluxWm2;
			cpuAcc.soundSplDb = std::max( cpuAcc.soundSplDb, s.soundSplDb );
		}
		need( std::isfinite( gpuBlast[i].incidentOverpressurePa ) &&
				  std::isfinite( gpuBlast[i].specificImpulsePaS ) &&
				  std::isfinite( gpuBlast[i].thermalFluxWm2 ),
			  "GPU blast field sample non-finite" );
		maxBlastErr = std::max(
			maxBlastErr, relOrAbsErr( gpuBlast[i].incidentOverpressurePa, cpuAcc.incidentOverpressurePa ) );
		maxBlastErr =
			std::max( maxBlastErr, relOrAbsErr( gpuBlast[i].specificImpulsePaS, cpuAcc.specificImpulsePaS ) );
		maxBlastErr = std::max( maxBlastErr, relOrAbsErr( gpuBlast[i].thermalFluxWm2, cpuAcc.thermalFluxWm2 ) );
	}
	need( maxBlastErr < 1.0e-4f, "GPU vs CPU blast-field parity error exceeded 1e-4" );

	// 5D. Strict Zero Steady-State Heap Allocation Proof (2,000 fragments + detonation + step + bus).
	ConfigRegistry reg( root );
	const BallisticsAndFirearmsConfig& balCfg = *BallisticsAndFirearmsConfig::loadDefaultConfig( reg ).value();
	const ExplosionsAndFragmentationConfig& expCfg =
		*ExplosionsAndFragmentationConfig::loadDefaultConfig( reg ).value();

	PhysicalFieldBus bus;
	PhysicalFieldBusConfig busCfg{};
	bus.initialize( busCfg );
	BallisticsEngine bal( balCfg );
	ExplosionEngine expEng( expCfg );
	expEng.attachToFieldBus( bus );
	need( bal.addCollider( wall ), "Failed adding collider for zero-alloc probe" );

	DetonationDesc zeroAllocDet{};
	zeroAllocDet.posM = simd_float3{ 0, 0, 2.0f };
	zeroAllocDet.regime = kExplosiveC4Rdx;
	zeroAllocDet.casingGeometry = kCasingCylindricalShell;
	zeroAllocDet.chargeMassKg = 1.0f;
	zeroAllocDet.casingMassKg = 2.0f;
	zeroAllocDet.requestedFragmentCount = 2000u;
	zeroAllocDet.deterministicSeed = 12345u;

	uint64_t steadyStateAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		bus.beginFrame();
		const auto det = expEng.detonate( zeroAllocDet, &bal, &bus );
		need( det.fragmentsSpawned == 2000u, "Zero-alloc detonation failed to spawn fragments" );
		for ( int f = 0; f < 10; ++f ) {
			bus.beginFrame();
			expEng.step( 1.0f / 120.0f, &bal, &bus );
			bal.step( 1.0f / 120.0f, &bus );
		}
		steadyStateAllocs = probe.allocations();
	}
	expEng.detachFromFieldBus( bus );
	need( steadyStateAllocs == 0ull,
		  "Steady-state detonation + 10 steps of 2,000 fragments allocated on heap: " +
			  std::to_string( steadyStateAllocs ) );

	std::printf( "[PASS] Suite 5: Metal 3.1 -Werror GPU 10,000-fragment parity (gen=%.3f ms err=%.2e, "
				 "10x step=%.3f ms err=%.2e hits=%u, 2048-pt blast=%.3f ms err=%.2e) & 0 steady-state allocs\n",
				 fragGenGpuMs, maxGenErr, totalStepGpuMs, maxStepErr, gpuHitCount, blastGpuMs, maxBlastErr );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Apple Silicon Metal GPU device available" );
			std::printf( "=== Wave B Lane 6: Ballistics, Firearms, Explosions & Fragmentation Test (%s) ===\n",
						 gpu.name.UTF8String );

			testSuite0AbiAndMirroredConfigs();
			testSuite1AllEraFirearms();
			testSuite2ExternalBallistics6Dof();
			testSuite3TerminalBallistics();
			testSuite4ExplosionsFragmentationAndCookoff();
			testSuite5GpuParityPerformanceAndZeroAlloc( gpu );

			std::printf(
				"ALL BALLISTICS & EXPLOSIONS SUITES PASSED (0 failures, 0 NaN/Inf, 0 steady-state allocs)\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::cerr << "[FAIL] " << ex.what() << "\n";
			return 1;
		}
	}
}
