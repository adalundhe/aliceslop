// Verification suite for OrraMetal Vehicles, Aviation, Watercraft & Mechanical Machinery Dynamics:
//   - OrraMetal/Engine/Physics/Vehicles/VehicleAndMachineryDynamics.h
//   - OrraMetal/Engine/Physics/Vehicles/VehicleAndMachineryDynamics.hpp
//   - OrraMetal/Engine/Config/Physics/Vehicles/vehicle_and_machinery_dynamics_config.json

#import <Foundation/Foundation.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Vehicles/VehicleAndMachineryDynamics.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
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
using namespace engine::physics::vehicles;

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << #a << " (" << _a << ") - "     \
					  << #b << " (" << _b << ")| > " << _e << "\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

struct ConstantWindProducer {
	VehVec3 velWorldMps{ 0.0f, 0.0f, 0.0f };
	float densityKgM3 = 1.225f;
	float overpressurePa = 0.0f;
	uint32_t mediumFlags = kMediumGas;

	static bool sample( void* ctx, simd_float3, VelocityPressureSample& out ) noexcept {
		const auto* self = static_cast<const ConstantWindProducer*>( ctx );
		out.velX = self->velWorldMps.x;
		out.velY = self->velWorldMps.y;
		out.velZ = self->velWorldMps.z;
		out.densityKgM3 = self->densityKgM3;
		out.overpressurePa = self->overpressurePa;
		out.mediumFlags = self->mediumFlags;
		return true;
	}
};

struct ConstantSurfaceLiquidProducer {
	SurfaceLiquidSample sampleValue{};

	static bool sample( void* ctx, simd_float3, SurfaceLiquidSample& out ) noexcept {
		const auto* self = static_cast<const ConstantSurfaceLiquidProducer*>( ctx );
		out = self->sampleValue;
		return true;
	}
};

struct CustomGroundProvider {
	GroundContactSample value{};

	static bool query( void* ctx, VehVec3, GroundContactSample& out ) noexcept {
		const auto* self = static_cast<const CustomGroundProvider*>( ctx );
		out = self->value;
		return true;
	}
};

// ============================================================================
// Suite 0: Mirrored Config, Negative Overrides, Valid Overrides & 0-B Opt-In
// ============================================================================
VehicleAndMachineryDynamicsConfig testConfigAndZeroCostDisabled() {
	ConfigRegistry reg;
	auto baseRes = VehicleAndMachineryDynamicsConfig::loadDefaultConfig( reg );
	CHECK( bool( baseRes ) );
	if ( !baseRes ) {
		std::cerr << "Config load error: " << baseRes.error().format() << "\n";
		return VehicleAndMachineryDynamicsConfig{};
	}
	const VehicleAndMachineryDynamicsConfig baseCfg = *baseRes.value();
	CHECK( baseCfg.enabled );
	CHECK_NEAR( baseCfg.gravityMps2, 9.80665f, 1.0e-4f );
	CHECK_NEAR( baseCfg.frictionDryAsphalt, 1.0f, 1.0e-4f );
	CHECK( baseCfg.frictionIce < baseCfg.frictionWetAsphalt );
	CHECK( baseCfg.frictionWetAsphalt < baseCfg.frictionDryAsphalt );

	// Negative override 1: Unknown / misspelled key must fail loudly with UnknownKey
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Physics/Vehicles/VehicleAndMachineryDynamics",
									  R"({"unknown_tyre_knob": 42})" );
		auto res = VehicleAndMachineryDynamicsConfig::loadDefaultConfig( badReg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::UnknownKey );
		}
	}

	// Negative override 2: Out-of-range fixed_time_step_sec
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Physics/Vehicles/VehicleAndMachineryDynamics",
									  R"({"fixed_time_step_sec": -0.01})" );
		auto res = VehicleAndMachineryDynamicsConfig::loadDefaultConfig( badReg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::RangeViolation );
		}
	}

	// Negative override 3: Cross-field planing_froude_onset >= planing_froude_full
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Physics/Vehicles/VehicleAndMachineryDynamics",
									  R"({"planing_froude_onset": 1.5, "planing_froude_full": 1.2})" );
		auto res = VehicleAndMachineryDynamicsConfig::loadDefaultConfig( badReg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::RangeViolation );
		}
	}

	// Negative override 4: Cross-field friction_ice > friction_dry_asphalt
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Physics/Vehicles/VehicleAndMachineryDynamics",
									  R"({"friction_ice": 1.5, "friction_dry_asphalt": 1.0})" );
		auto res = VehicleAndMachineryDynamicsConfig::loadDefaultConfig( badReg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::RangeViolation );
		}
	}

	// Negative override 5: Schema version mismatch
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Physics/Vehicles/VehicleAndMachineryDynamics",
									  R"({"schema_version": 2})" );
		auto res = VehicleAndMachineryDynamicsConfig::loadDefaultConfig( badReg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::SchemaVersionMismatch );
		}
	}

	// Negative override 6: Type mismatch
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Physics/Vehicles/VehicleAndMachineryDynamics", R"({"enabled": "yes"})" );
		auto res = VehicleAndMachineryDynamicsConfig::loadDefaultConfig( badReg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::TypeMismatch );
		}
	}

	// Negative override 7: Missing required key from memory JSON
	{
		ConfigRegistry badReg;
		auto res = badReg.loadFromMemory<VehicleAndMachineryDynamicsConfig>( "missing_key",
																			 R"({"schema_version": 1})" );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	// Valid programmatic override reaches simulation (override gravity to lunar 1.62 m/s^2)
	{
		ConfigRegistry lunarReg;
		lunarReg.setEngineOverrideJson( "Physics/Vehicles/VehicleAndMachineryDynamics",
										R"({"gravity_mps2": 1.62})" );
		auto lunarRes = VehicleAndMachineryDynamicsConfig::loadDefaultConfig( lunarReg );
		CHECK( bool( lunarRes ) );
		if ( lunarRes ) {
			CHECK_NEAR( lunarRes.value()->gravityMps2, 1.62f, 1.0e-4f );
			VehicleAndMachineryWorld lunarWorld( *lunarRes.value() );
			auto fw = lunarWorld.createFixedWing( makeLightTrainerAircraftSpec(), { 0.0f, 0.0f, 500.0f },
												  { 0.0f, 0.0f, 0.0f } );
			CHECK( fw.valid() );
			for ( int i = 0; i < 60; ++i ) {
				lunarWorld.stepFixed( 1.0f / 60.0f );
			}
			const auto* st = lunarWorld.fixedWingState( fw );
			CHECK( st != nullptr );
			if ( st != nullptr ) {
				// Freefall from rest for 1.0 s under 1.62 m/s^2 -> vz near -1.62 m/s (vs -9.81 m/s on Earth).
				CHECK( st->body.velocityMps.z > -2.2f && st->body.velocityMps.z < -1.2f );
			}
		}
	}

	// Opt-in disabled mode: strictly 0 B allocated, 0 heap allocations, 0 work
	{
		VehicleAndMachineryDynamicsConfig disabledCfg = baseCfg;
		disabledCfg.enabled = false;
		ScopedZeroAllocProbe probe;
		VehicleAndMachineryWorld disabledWorld( disabledCfg );
		CHECK( !disabledWorld.isEnabled() );
		CHECK( disabledWorld.allocatedBytes() == 0u );
		CHECK( !disabledWorld.createWheeledVehicle( makeSportsSedanSpec() ).valid() );
		CHECK( disabledWorld.step( 1.0f / 60.0f ) == 0u );
		CHECK( probe.allocations() == 0ull );
	}

	return baseCfg;
}

// ============================================================================
// Suite 1: Wheeled Vehicles (Pacejka MF6.2, Acceleration, ABS vs Locked,
//          Cornering Yaw Stability, ESP, Wet/Ice & Wind PhysicalFieldBus)
// ============================================================================
void testWheeledVehicles( const VehicleAndMachineryDynamicsConfig& cfg ) {
	// 1A: Pacejka MF6.2 pure analytical properties (load sensitivity, peak vs locked, ellipse, camber)
	{
		PacejkaMf62Params p{};
		const auto atNominal = evaluatePacejkaMf62( p, { 4000.0f, -0.12f, 0.0f, 0.0f, 1.0f } );
		const auto atDoubleLoad = evaluatePacejkaMf62( p, { 8000.0f, -0.12f, 0.0f, 0.0f, 1.0f } );
		const auto atLocked = evaluatePacejkaMf62( p, { 4000.0f, -1.00f, 0.0f, 0.0f, 1.0f } );
		const auto atCombined = evaluatePacejkaMf62( p, { 4000.0f, -0.12f, 0.08f, 0.0f, 1.0f } );
		const auto atLockedSteer = evaluatePacejkaMf62( p, { 4000.0f, -1.00f, 0.08f, 0.0f, 1.0f } );
		const auto atCamberOnly = evaluatePacejkaMf62( p, { 4000.0f, 0.0f, 0.0f, 0.08f, 1.0f } );

		CHECK( atDoubleLoad.muX < atNominal.muX ); // load sensitivity
		CHECK( std::fabs( atDoubleLoad.fxN ) > std::fabs( atNominal.fxN ) );
		CHECK( std::fabs( atNominal.fxN ) > 1.35f * std::fabs( atLocked.fxN ) ); // peak > locked slide
		CHECK( atCombined.combinedUtilization <= 1.0001f );
		CHECK( atCombined.gxa < 1.0f && atCombined.gyk < 1.0f );
		CHECK( std::fabs( atCombined.fyN ) >
			   5.0f * std::fabs( atLockedSteer.fyN ) ); // ABS preserves steer grip
		CHECK( atCamberOnly.fyN > 150.0f );				// camber thrust at alpha=0

		// Ackermann geometry: left turn steers inner left wheel sharper than outer right wheel
		float leftA = 0.0f;
		float rightA = 0.0f;
		computeAckermannSteerAngles( 0.35f, 2.70f, 1.60f, 1.0f, leftA, rightA );
		CHECK( leftA > 0.35f && rightA > 0.0f && leftA > rightA );
	}

	// 1B: Sports sedan acceleration through gears, turbo spool & drivetrain
	{
		VehicleAndMachineryWorld world( cfg );
		auto h = world.createWheeledVehicle( makeSportsSedanSpec() );
		CHECK( h.valid() );
		WheeledVehicleControls ctrl{};
		ctrl.throttle01 = 1.0f;
		CHECK( world.setWheeledControls( h, ctrl ) );

		float maxBoost = 0.0f;
		uint32_t maxGear = 2u;
		for ( int i = 0; i < 720; ++i ) { // 6.0 seconds @ 120 Hz
			world.stepFixed( cfg.fixedTimeStepSec );
			const auto* st = world.wheeledState( h );
			CHECK( st != nullptr );
			maxBoost = std::max( maxBoost, st->turboBoostBar );
			maxGear = std::max( maxGear, st->currentGear );
		}
		const auto* st = world.wheeledState( h );
		CHECK( st->forwardSpeedMps > 18.0f );
		CHECK( st->body.positionM.x > 45.0f );
		CHECK( maxBoost > 0.50f );
		CHECK( maxGear >= 3u ); // automatic gearbox shifted up
		CHECK( st->engineRpm <= 7600.0f );
		CHECK( world.verifyAllStatesFinite() );
	}

	// 1C: ABS vs Locked-Wheel Braking from 25 m/s (shorter stopping distance + preserved steering)
	{
		auto runBraking = [&]( bool enableAbs, float steerDuringBrake, float& outStopDistM, float& outLateralM,
							   bool& outSawAbs, float& outMidBrakeMinWheelOmega ) {
			VehicleAndMachineryWorld world( cfg );
			WheeledVehicleSpec spec = makeSportsSedanSpec();
			spec.enableAbs = enableAbs;
			auto h = world.createWheeledVehicle( spec, { 0.0f, 0.0f, 0.52f } );
			auto* stMut = world.wheeledStateMutable( h );
			stMut->body.velocityMps = { 25.0f, 0.0f, 0.0f };
			stMut->currentGear = 1u; // neutral / clutch disengaged for pure braking comparison
			for ( uint32_t i = 0u; i < 4u; ++i ) {
				stMut->wheels[i].omegaRadS = 25.0f / spec.wheels[i].radiusM;
			}
			WheeledVehicleControls coastCtrl{};
			coastCtrl.clutchCmd = 1.0f;
			CHECK( world.setWheeledControls( h, coastCtrl ) );
			// Brief settle at cruise before slamming brakes
			for ( int i = 0; i < 12; ++i ) {
				world.stepFixed( cfg.fixedTimeStepSec );
			}
			const float xStart = world.wheeledState( h )->body.positionM.x;
			WheeledVehicleControls brakeCtrl{};
			brakeCtrl.brake01 = 1.0f;
			brakeCtrl.steerCmd = steerDuringBrake;
			brakeCtrl.clutchCmd = 1.0f;
			CHECK( world.setWheeledControls( h, brakeCtrl ) );

			outSawAbs = false;
			outMidBrakeMinWheelOmega = 1.0e6f;
			for ( int i = 0; i < 720; ++i ) {
				world.stepFixed( cfg.fixedTimeStepSec );
				const auto* st = world.wheeledState( h );
				if ( st->absActive ) {
					outSawAbs = true;
				}
				if ( i >= 30 && i <= 120 && st->forwardSpeedMps > 10.0f ) {
					for ( uint32_t w = 0u; w < 4u; ++w ) {
						outMidBrakeMinWheelOmega =
							std::min( outMidBrakeMinWheelOmega, st->wheels[w].omegaRadS );
					}
				}
				if ( st->forwardSpeedMps <= 0.3f ) {
					break;
				}
			}
			const auto* stEnd = world.wheeledState( h );
			outStopDistM = stEnd->body.positionM.x - xStart;
			outLateralM = stEnd->body.positionM.y;
		};

		float distAbs = 0.0f;
		float latAbs = 0.0f;
		bool sawAbs = false;
		float minOmegaAbs = 0.0f;
		runBraking( true, 0.0f, distAbs, latAbs, sawAbs, minOmegaAbs );

		float distLocked = 0.0f;
		float latLocked = 0.0f;
		bool sawLockedAbs = false;
		float minOmegaLocked = 0.0f;
		runBraking( false, 0.0f, distLocked, latLocked, sawLockedAbs, minOmegaLocked );

		CHECK( sawAbs );
		CHECK( !sawLockedAbs );
		CHECK( minOmegaAbs > 15.0f );	// ABS keeps wheels rotating
		CHECK( minOmegaLocked < 1.0f ); // Locked braking locks wheels to ~0 rad/s
		CHECK( distAbs < distLocked * 0.85f );
		CHECK( std::fabs( latAbs ) < 0.5f && std::fabs( latLocked ) < 0.5f );

		// Braking while steering left: ABS retains lateral steering response; locked wheels plow
		float distSteerAbs = 0.0f;
		float latSteerAbs = 0.0f;
		bool sawSteerAbs = false;
		float omegaSteerAbs = 0.0f;
		runBraking( true, 0.45f, distSteerAbs, latSteerAbs, sawSteerAbs, omegaSteerAbs );

		float distSteerLock = 0.0f;
		float latSteerLock = 0.0f;
		bool sawSteerLock = false;
		float omegaSteerLock = 0.0f;
		runBraking( false, 0.45f, distSteerLock, latSteerLock, sawSteerLock, omegaSteerLock );

		CHECK( sawSteerAbs && !sawSteerLock );
		CHECK( distSteerAbs > 10.0f && distSteerLock > 10.0f );
		CHECK( omegaSteerAbs > 10.0f && omegaSteerLock < 2.0f );
		CHECK( latSteerAbs > 1.5f );
		CHECK( latSteerAbs > latSteerLock * 2.0f );
	}

	// 1D: Steady-state cornering yaw stability & ESP intervention
	{
		VehicleAndMachineryWorld world( cfg );
		WheeledVehicleSpec spec = makeSportsSedanSpec();
		auto h = world.createWheeledVehicle( spec, { 0.0f, 0.0f, 0.52f } );
		auto* stMut = world.wheeledStateMutable( h );
		stMut->body.velocityMps = { 18.0f, 0.0f, 0.0f };
		stMut->currentGear = 4u;
		stMut->engineRpm = 2900.0f;
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			stMut->wheels[i].omegaRadS = 18.0f / spec.wheels[i].radiusM;
		}
		WheeledVehicleControls turnCtrl{};
		turnCtrl.throttle01 = 0.28f;
		turnCtrl.steerCmd = 0.25f;
		CHECK( world.setWheeledControls( h, turnCtrl ) );

		float yawRateMin = 1.0e6f;
		float yawRateMax = -1.0e6f;
		for ( int i = 0; i < 420; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
			const auto* st = world.wheeledState( h );
			if ( i >= 240 ) { // steady-state window [2.0s .. 3.5s]
				yawRateMin = std::min( yawRateMin, st->yawRateRadS );
				yawRateMax = std::max( yawRateMax, st->yawRateRadS );
			}
		}
		const auto* st = world.wheeledState( h );
		CHECK( yawRateMin > 0.12f );
		CHECK( yawRateMax < 1.20f );
		CHECK( ( yawRateMax - yawRateMin ) < 0.20f ); // steady yaw rate, no spin-out or oscillation
		CHECK( std::fabs( engine::physics::vehicles::detail::quatRollRad( st->body.orientation ) ) < 0.22f );

		// ESP yaw-disturbance rejection
		auto runEspDisturbance = [&]( bool espOn, bool& outEspTriggered ) -> float {
			VehicleAndMachineryWorld wEsp( cfg );
			WheeledVehicleSpec sEsp = makeSportsSedanSpec();
			sEsp.enableEsp = espOn;
			auto hv = wEsp.createWheeledVehicle( sEsp, { 0.0f, 0.0f, 0.52f } );
			auto* m = wEsp.wheeledStateMutable( hv );
			m->body.velocityMps = { 22.0f, 0.0f, 0.0f };
			m->body.angularVelBodyRadS = { 0.0f, 0.0f, 0.95f }; // sudden oversteer kick
			m->currentGear = 4u;
			m->engineRpm = 3500.0f;
			for ( uint32_t i = 0u; i < 4u; ++i ) {
				m->wheels[i].omegaRadS = 22.0f / sEsp.wheels[i].radiusM;
			}
			WheeledVehicleControls espCtrl{};
			espCtrl.clutchCmd = 1.0f;
			CHECK( wEsp.setWheeledControls( hv, espCtrl ) );
			outEspTriggered = false;
			for ( int i = 0; i < 60; ++i ) {
				wEsp.stepFixed( cfg.fixedTimeStepSec );
				if ( wEsp.wheeledState( hv )->espActive ) {
					outEspTriggered = true;
				}
			}
			return std::fabs( wEsp.wheeledState( hv )->yawRateRadS );
		};
		bool espFired = false;
		bool espOffFired = false;
		const float yawAfterEspOn = runEspDisturbance( true, espFired );
		const float yawAfterEspOff = runEspDisturbance( false, espOffFired );
		CHECK( espFired );
		CHECK( !espOffFired );
		CHECK( yawAfterEspOn < yawAfterEspOff );
	}

	// 1E: Wet/Ice surface slip degradation & headwind drag via PhysicalFieldBus
	{
		PhysicalFieldBusConfig busCfg{};
		PhysicalFieldBus bus( busCfg );

		ConstantSurfaceLiquidProducer iceProd{};
		iceProd.sampleValue.filmThicknessMm = 2.0f;
		iceProd.sampleValue.poreSaturation01 = 1.0f;
		iceProd.sampleValue.frictionMultiplier = 0.85f;
		iceProd.sampleValue.primarySpeciesId = kLiquidSpeciesFreshWater;
		iceProd.sampleValue.surfaceFlags = kSurfFlagFrozenIce;
		const auto iceHandle =
			bus.surfaceLiquid().registerProducer( &ConstantSurfaceLiquidProducer::sample, &iceProd );
		CHECK( iceHandle != kInvalidProducerHandle );

		auto brakeDistOnBus = [&]( const PhysicalFieldBus* attachedBus, float& outAvgMu ) -> float {
			VehicleAndMachineryWorld w( cfg );
			w.attachPhysicalFieldBus( attachedBus );
			WheeledVehicleSpec s = makeSportsSedanSpec();
			auto hv = w.createWheeledVehicle( s, { 0.0f, 0.0f, 0.52f } );
			auto* m = w.wheeledStateMutable( hv );
			m->body.velocityMps = { 16.0f, 0.0f, 0.0f };
			m->currentGear = 1u;
			for ( uint32_t i = 0u; i < 4u; ++i ) {
				m->wheels[i].omegaRadS = 16.0f / s.wheels[i].radiusM;
			}
			WheeledVehicleControls bc{};
			bc.brake01 = 1.0f;
			bc.clutchCmd = 1.0f;
			CHECK( w.setWheeledControls( hv, bc ) );
			for ( int i = 0; i < 480; ++i ) {
				w.stepFixed( cfg.fixedTimeStepSec );
				if ( w.wheeledState( hv )->forwardSpeedMps <= 0.5f ) {
					break;
				}
			}
			const auto* st = w.wheeledState( hv );
			outAvgMu = 0.25f * ( st->wheels[0].effectiveFrictionScale + st->wheels[1].effectiveFrictionScale +
								 st->wheels[2].effectiveFrictionScale + st->wheels[3].effectiveFrictionScale );
			return st->body.positionM.x;
		};

		float muDry = 0.0f;
		float muIce = 0.0f;
		const float distDry = brakeDistOnBus( nullptr, muDry );
		const float distIce = brakeDistOnBus( &bus, muIce );
		CHECK( muIce < 0.30f * muDry );
		CHECK( distIce > distDry * 2.2f );

		// Ambient headwind from VelocityAndPressurePort slows coasting vehicle
		bus.surfaceLiquid().clearProducers();
		ConstantWindProducer headwind{};
		headwind.velWorldMps = { -35.0f, 0.0f, 0.0f };
		const auto windHandle =
			bus.velocityPressure().registerProducer( &ConstantWindProducer::sample, &headwind );
		CHECK( windHandle != kInvalidProducerHandle );

		auto coastSpeed = [&]( const PhysicalFieldBus* attachedBus ) -> float {
			VehicleAndMachineryWorld w( cfg );
			w.attachPhysicalFieldBus( attachedBus );
			WheeledVehicleSpec s = makeSportsSedanSpec();
			auto hv = w.createWheeledVehicle( s, { 0.0f, 0.0f, 0.52f } );
			auto* m = w.wheeledStateMutable( hv );
			m->body.velocityMps = { 25.0f, 0.0f, 0.0f };
			for ( uint32_t i = 0u; i < 4u; ++i ) {
				m->wheels[i].omegaRadS = 25.0f / s.wheels[i].radiusM;
			}
			WheeledVehicleControls neutral{};
			neutral.clutchCmd = 1.0f;
			CHECK( w.setWheeledControls( hv, neutral ) );
			for ( int i = 0; i < 240; ++i ) {
				w.stepFixed( cfg.fixedTimeStepSec );
			}
			return w.wheeledState( hv )->forwardSpeedMps;
		};
		CHECK( coastSpeed( &bus ) < coastSpeed( nullptr ) - 1.5f );
	}
}

// ============================================================================
// Suite 2: Tracked / Armored Vehicles (Bogies, Neutral Turn, Bekker-Wong Mud)
// ============================================================================
void testTrackedVehicles( const VehicleAndMachineryDynamicsConfig& cfg ) {
	// 2A: Neutral turn in place (left/right counter-rotating tracks, large yaw, minimal drift)
	{
		VehicleAndMachineryWorld world( cfg );
		auto h = world.createTrackedVehicle( makeArmoredTankSpec() );
		CHECK( h.valid() );

		// Settle suspension on rigid ground
		for ( int i = 0; i < 60; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* settled = world.trackedState( h );
		CHECK( settled->leftTrack.groundedRoadwheels == 6u );
		CHECK( settled->rightTrack.groundedRoadwheels == 6u );
		const float totalNormal = settled->leftTrack.totalNormalLoadN + settled->rightTrack.totalNormalLoadN;
		CHECK_NEAR( totalNormal, makeArmoredTankSpec().massKg * cfg.gravityMps2,
					makeArmoredTankSpec().massKg * cfg.gravityMps2 * 0.05f );

		const VehVec3 startPos = settled->body.positionM;
		TrackedVehicleControls neutralTurn{};
		neutralTurn.throttleCmd = 0.0f;
		neutralTurn.steerCmd = 1.0f; // full left neutral turn
		CHECK( world.setTrackedControls( h, neutralTurn ) );

		float cumulativeYaw = 0.0f;
		for ( int i = 0; i < 420; ++i ) { // 3.5 seconds
			world.stepFixed( cfg.fixedTimeStepSec );
			cumulativeYaw += world.trackedState( h )->yawRateRadS * cfg.fixedTimeStepSec;
		}
		const auto* turned = world.trackedState( h );
		const float dx = turned->body.positionM.x - startPos.x;
		const float dy = turned->body.positionM.y - startPos.y;
		const float driftM = std::hypot( dx, dy );

		CHECK( turned->leftTrack.beltSpeedMps < -1.0f );
		CHECK( turned->rightTrack.beltSpeedMps > 1.0f );
		CHECK( cumulativeYaw > 1.0f ); // > 57 deg in-place neutral turn
		CHECK( driftM < 0.6f );		   // stays effectively in place
		CHECK( world.verifyAllStatesFinite() );
	}

	// 2B: Bekker-Wong soft mud ground-pressure sinkage & compaction resistance vs rigid ground
	{
		CustomGroundProvider rigidGround{};
		rigidGround.value.surfaceKind = kGroundSurfaceDryAsphalt;
		rigidGround.value.soil.cohesionPa = 5000.0f;
		rigidGround.value.soil.frictionAngleRad = 0.68f;
		rigidGround.value.soil.kc = 0.0f;
		rigidGround.value.soil.kphi = 5.0e7f;
		rigidGround.value.soil.exponentN = 1.0f;

		CustomGroundProvider mudGround{};
		mudGround.value.surfaceKind = kGroundSurfaceMud;
		mudGround.value.soil.cohesionPa = 1800.0f;
		mudGround.value.soil.frictionAngleRad = 0.28f;
		mudGround.value.soil.shearDeformationKm = 0.045f;
		mudGround.value.soil.kc = 10000.0f;
		mudGround.value.soil.kphi = 180000.0f;
		mudGround.value.soil.exponentN = 0.70f;

		auto driveOnSoil = [&]( CustomGroundProvider& gp, float& outSinkM, float& outCompN ) -> float {
			VehicleAndMachineryWorld w( cfg );
			w.setGroundQueryCallback( &CustomGroundProvider::query, &gp );
			auto h = w.createTrackedVehicle( makeArmoredTankSpec() );
			TrackedVehicleControls fwd{};
			fwd.throttleCmd = 0.65f;
			CHECK( w.setTrackedControls( h, fwd ) );
			for ( int i = 0; i < 360; ++i ) {
				w.stepFixed( cfg.fixedTimeStepSec );
			}
			const auto* st = w.trackedState( h );
			outSinkM = 0.5f * ( st->leftTrack.sinkageM + st->rightTrack.sinkageM );
			outCompN = 0.5f * ( st->leftTrack.compactionResistanceN + st->rightTrack.compactionResistanceN );
			return st->forwardSpeedMps;
		};

		float rigidSink = 0.0f;
		float rigidComp = 0.0f;
		float mudSink = 0.0f;
		float mudComp = 0.0f;
		const float rigidSpeed = driveOnSoil( rigidGround, rigidSink, rigidComp );
		const float mudSpeed = driveOnSoil( mudGround, mudSink, mudComp );

		CHECK( rigidSink < 0.01f );
		CHECK( mudSink > 0.12f ); // deep sinkage on soft mud
		CHECK( mudSink > rigidSink * 15.0f );
		CHECK( mudComp > 3000.0f );
		CHECK( mudComp > rigidComp * 20.0f );
		CHECK( mudSpeed < rigidSpeed );
	}
}

// ============================================================================
// Suite 3: Aviation (Fixed-Wing Steady Level Flight, Stall Recovery, Wind &
//          Helicopter BEMT Hover Equilibrium + Vortex Ring State)
// ============================================================================
void testAviation( const VehicleAndMachineryDynamicsConfig& cfg ) {
	// 3A: Thin-airfoil analytical lift/induced-drag/stall oracle
	{
		AirfoilParams af{};
		const auto attached = evaluateThinAirfoilWithStall( af, 0.10f, 0.0f, 0.0f, 0.08f );
		const float expectedCl = af.clAlphaPerRad * ( 0.10f - af.zeroLiftAlphaRad );
		const float expectedCdi =
			( expectedCl * expectedCl ) / ( kVehiclePi * af.aspectRatio * af.oswaldEfficiencyE );
		CHECK_NEAR( attached.cl, expectedCl, 1.0e-4f );
		CHECK_NEAR( attached.cdInduced, expectedCdi, 1.0e-5f );
		CHECK( attached.stallFactor01 == 0.0f );

		const auto preStall = evaluateThinAirfoilWithStall( af, 0.22f, 0.0f, 0.0f, 0.08f );
		const auto postStall = evaluateThinAirfoilWithStall( af, 0.38f, 0.0f, 0.0f, 0.08f );
		CHECK( postStall.stallFactor01 > 0.95f );
		CHECK( postStall.cl < preStall.cl * 0.65f );
		CHECK( postStall.cdTotal > preStall.cdTotal * 1.4f );
	}

	// 3B: Fixed-wing steady level flight equilibrium + crosswind via PhysicalFieldBus
	{
		VehicleAndMachineryWorld world( cfg );
		const FixedWingSpec spec = makeLightTrainerAircraftSpec();
		auto h = world.createFixedWing( spec, { 0.0f, 0.0f, 500.0f }, { 55.0f, 0.0f, 0.0f } );
		CHECK( h.valid() );
		FixedWingControls cruise{};
		cruise.throttle01 = 0.71f;
		CHECK( world.setFixedWingControls( h, cruise ) );

		for ( int i = 0; i < 360; ++i ) { // 3.0 seconds
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* st = world.fixedWingState( h );
		const float weight = spec.massKg * cfg.gravityMps2;
		CHECK( !st->stalled );
		CHECK( st->airspeedMps > 48.0f && st->airspeedMps < 62.0f );
		CHECK( std::fabs( st->body.positionM.z - 500.0f ) < 8.0f );
		CHECK( std::fabs( st->totalLiftN - weight ) < weight * 0.18f );
		CHECK( world.verifyAllStatesFinite() );

		// Stall entry & pitch-down recovery
		FixedWingControls pullStall{};
		pullStall.throttle01 = 0.0f;
		pullStall.elevatorCmd = 1.0f; // pull nose sharply up into aerodynamic stall
		CHECK( world.setFixedWingControls( h, pullStall ) );
		bool enteredStall = false;
		float peakStall = 0.0f;
		for ( int i = 0; i < 360; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
			const auto* sNow = world.fixedWingState( h );
			peakStall = std::max( peakStall, sNow->maxStallFactor01 );
			if ( sNow->stalled ) {
				enteredStall = true;
				break;
			}
		}
		CHECK( enteredStall );
		CHECK( peakStall > 0.50f );

		// Recovery: push nose down + full power to unload angle of attack, then neutralize controls
		FixedWingControls recover{};
		recover.throttle01 = 1.0f;
		recover.elevatorCmd = -0.45f;
		CHECK( world.setFixedWingControls( h, recover ) );
		for ( int i = 0; i < 90; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		recover.throttle01 = 0.80f;
		recover.elevatorCmd = 0.0f;
		CHECK( world.setFixedWingControls( h, recover ) );
		for ( int i = 0; i < 300; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* stRec = world.fixedWingState( h );
		CHECK( !stRec->stalled );
		CHECK( stRec->airspeedMps > 35.0f );
		CHECK( world.verifyAllStatesFinite() );

		// Crosswind integration via VelocityAndPressurePort
		PhysicalFieldBus bus( PhysicalFieldBusConfig{} );
		ConstantWindProducer crosswind{};
		crosswind.velWorldMps = { 0.0f, 18.0f, 0.0f };
		CHECK( bus.velocityPressure().registerProducer( &ConstantWindProducer::sample, &crosswind ) !=
			   kInvalidProducerHandle );
		VehicleAndMachineryWorld windWorld( cfg );
		windWorld.attachPhysicalFieldBus( &bus );
		auto hw = windWorld.createFixedWing( spec, { 0.0f, 0.0f, 500.0f }, { 55.0f, 0.0f, 0.0f } );
		CHECK( windWorld.setFixedWingControls( hw, cruise ) );
		for ( int i = 0; i < 120; ++i ) {
			windWorld.stepFixed( cfg.fixedTimeStepSec );
		}
		CHECK( std::fabs( windWorld.fixedWingState( hw )->body.positionM.y ) > 1.0f );
	}

	// 3C: Helicopter BEMT hover collective equilibrium + Vortex Ring State & recovery
	{
		VehicleAndMachineryWorld world( cfg );
		const RotorcraftSpec spec = makeUtilityHelicopterSpec();
		const float weight = spec.massKg * cfg.gravityMps2;
		auto h = world.createRotorcraft( spec, { 0.0f, 0.0f, 100.0f } );
		CHECK( h.valid() );

		RotorcraftControls hover{};
		hover.collective01 = 0.530f;
		hover.enableHeadingHold = true;
		CHECK( world.setRotorcraftControls( h, hover ) );

		for ( int i = 0; i < 360; ++i ) { // 3.0 seconds
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* stHover = world.rotorcraftState( h );
		CHECK( !stHover->inVortexRingState );
		CHECK_NEAR( stHover->mainRotorThrustN, weight, weight * 0.08f );
		CHECK( std::fabs( stHover->body.positionM.z - 100.0f ) < 3.5f );
		CHECK( std::fabs( stHover->body.angularVelBodyRadS.z ) < 0.08f );
		CHECK( stHover->tailRotorThrustN > 500.0f ); // anti-torque tail rotor actively balancing main torque
		const float hoverThrust = stHover->mainRotorThrustN;

		// Vortex Ring State: steep vertical descent (-8.0 m/s, zero horizontal speed) at SAME collective
		auto* stMut = world.rotorcraftStateMutable( h );
		stMut->body.velocityMps = { 0.0f, 0.0f, -8.0f };
		world.stepFixed( cfg.fixedTimeStepSec );
		const auto* stVrs = world.rotorcraftState( h );
		CHECK( stVrs->inVortexRingState );
		CHECK( stVrs->vrsSeverity01 > 0.70f );
		CHECK( stVrs->mainRotorInducedVelMps > stVrs->hoverInducedVelMps * 1.25f );
		CHECK( stVrs->mainRotorThrustN < hoverThrust * 0.65f );

		// Forward-airspeed VRS escape (Vuichard / forward cyclic recovery) washes out vortex ring
		stMut->body.velocityMps = { 12.0f, 0.0f, -8.0f };
		world.stepFixed( cfg.fixedTimeStepSec );
		const auto* stClear = world.rotorcraftState( h );
		CHECK( !stClear->inVortexRingState );
		CHECK( stClear->vrsSeverity01 < 0.10f );
		CHECK( stClear->mainRotorThrustN > hoverThrust * 1.10f );
		CHECK( world.verifyAllStatesFinite() );
	}
}

// ============================================================================
// Suite 4: Watercraft (Hydrostatic Equilibrium, Froude Planing, Hydrofoil
//          Takeoff & Water Current via PhysicalFieldBus)
// ============================================================================
void testWatercraft( const VehicleAndMachineryDynamicsConfig& cfg ) {
	// 4A: Archimedes hydrostatic equilibrium & wave-slam damping
	float staticDraftM = 0.0f;
	{
		VehicleAndMachineryWorld world( cfg );
		const WatercraftSpec spec = makePlaningBoatSpec();
		const float weight = spec.massKg * cfg.gravityMps2;
		// Drop from 0.65 m above calm water to exercise wave-slam vertical damping
		auto h = world.createWatercraft( spec, { 0.0f, 0.0f, 0.65f } );
		CHECK( h.valid() );

		for ( int i = 0; i < 600; ++i ) { // 5.0 seconds settle
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* st = world.watercraftState( h );
		CHECK_NEAR( st->buoyancyForceN, weight, weight * 0.04f );
		CHECK( std::fabs( st->body.velocityMps.z ) < 0.06f );
		CHECK( st->hullDraftM > 0.08f && st->hullDraftM < 0.35f );
		CHECK( st->submergedHullPanels >= 6u );
		CHECK( std::fabs( engine::physics::vehicles::detail::quatRollRad( st->body.orientation ) ) < 0.05f );
		staticDraftM = st->hullDraftM;
		CHECK( world.verifyAllStatesFinite() );

		// 4B: Froude-number planing lift transition at high speed
		WatercraftControls planingCtrl{};
		planingCtrl.throttleCmd = 1.0f;
		CHECK( world.setWatercraftControls( h, planingCtrl ) );
		for ( int i = 0; i < 720; ++i ) { // 6.0 seconds full throttle
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* stPlane = world.watercraftState( h );
		CHECK( stPlane->forwardSpeedThroughWaterMps > 11.0f );
		CHECK( stPlane->froudeNumber > cfg.planingFroudeFull );
		CHECK( stPlane->planingBlend01 > 0.95f );
		CHECK( stPlane->planingLiftN > weight * 0.30f );
		CHECK( stPlane->hullDraftM < staticDraftM * 0.78f ); // hull rises onto plane

		// Rudder / waterjet turn test
		WatercraftSpec jetSpec = makePlaningBoatSpec();
		jetSpec.propulsionKind = kWaterPropulsionWaterjet;
		auto hJet = world.createWatercraft( jetSpec, { 0.0f, 20.0f, 0.25f } );
		WatercraftControls jetTurn{};
		jetTurn.throttleCmd = 0.8f;
		jetTurn.rudderCmd = 0.7f;
		CHECK( world.setWatercraftControls( hJet, jetTurn ) );
		for ( int i = 0; i < 300; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		CHECK( engine::physics::vehicles::detail::quatYawRad(
				   world.watercraftState( hJet )->body.orientation ) > 0.25f );
	}

	// 4C: Hydrofoil takeoff (hull clears water surface completely, foil-borne flight)
	{
		VehicleAndMachineryWorld world( cfg );
		const WatercraftSpec spec = makeHydrofoilCraftSpec();
		const float weight = spec.massKg * cfg.gravityMps2;
		auto h = world.createWatercraft( spec, { 0.0f, 0.0f, 0.12f } );
		auto* stMut = world.watercraftStateMutable( h );
		stMut->body.velocityMps = { 12.0f, 0.0f, 0.0f };
		WatercraftControls foilRun{};
		foilRun.throttleCmd = 0.85f;
		CHECK( world.setWatercraftControls( h, foilRun ) );

		for ( int i = 0; i < 480; ++i ) { // 4.0 seconds
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* st = world.watercraftState( h );
		CHECK( st->foilBorne );
		CHECK( st->submergedHullPanels == 0u );
		CHECK( st->submergedHydrofoils >= 2u );
		CHECK( st->hullKeelClearanceM > 0.15f );
		CHECK( st->hydrofoilLiftN > weight * 0.80f );
		CHECK( world.verifyAllStatesFinite() );
	}

	// 4D: Ambient water current via PhysicalFieldBus::VelocityAndPressurePort
	{
		PhysicalFieldBus bus( PhysicalFieldBusConfig{} );
		ConstantWindProducer riverCurrent{};
		riverCurrent.velWorldMps = { 3.5f, 0.0f, 0.0f };
		riverCurrent.densityKgM3 = 1000.0f;
		riverCurrent.mediumFlags = kMediumLiquid;
		CHECK( bus.velocityPressure().registerProducer( &ConstantWindProducer::sample, &riverCurrent ) !=
			   kInvalidProducerHandle );

		VehicleAndMachineryWorld world( cfg );
		world.attachPhysicalFieldBus( &bus );
		auto h = world.createWatercraft( makePlaningBoatSpec(), { 0.0f, 0.0f, 0.25f } );
		for ( int i = 0; i < 480; ++i ) { // drift 4.0 s with zero throttle
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* st = world.watercraftState( h );
		CHECK( st->body.velocityMps.x > 1.2f );
		CHECK( st->body.positionM.x > 3.0f );
	}
}

// ============================================================================
// Suite 5: Mechanical Machinery (Gear Train, Belt Drive, Cable Winch,
//          Hydraulic/Pneumatic Pistons & Flywheels)
// ============================================================================
void testMechanicalMachinery( const VehicleAndMachineryDynamicsConfig& cfg ) {
	VehicleAndMachineryWorld world( cfg );

	// 5A: Gear train backlash deadzone, ratio & torque/power conservation
	{
		GearTrainSpec gs{};
		gs.stageCount = 1u;
		gs.stageRatios[0] = 4.0f;
		gs.stageEfficiencies[0] = 0.92f;
		gs.stageBacklashRad[0] = 0.02f;
		gs.inputViscousDampingNmS = 0.0f;
		gs.outputViscousDampingNmS = 0.0f;

		// Analytical backlash deadzone check
		float tIn = 0.0f;
		float tOut = 0.0f;
		float pen = 0.0f;
		evaluateGearMeshTorque( 0.005f, 0.0f, 0.0f, 0.0f, 4.0f, 0.02f, 18000.0f, 45.0f, 0.92f, tIn, tOut, pen );
		CHECK( tIn == 0.0f && tOut == 0.0f && pen == 0.0f );

		auto h = world.createGearTrain( gs );
		CHECK( h.valid() );
		// Steady-state balance: tau_in = 50 Nm -> max output torque = 0.92 * 4 * 50 = 184 Nm.
		// Apply load = 176 Nm so train spins up smoothly and converges to tight steady-state ratio.
		CHECK( world.setGearTrainControls( h, { 50.0f, 176.0f } ) );
		for ( int i = 0; i < 360; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* st = world.gearTrainState( h );
		CHECK( st->shaftOmegaRadS[1] > 1.0f );
		CHECK_NEAR( st->shaftOmegaRadS[0] / st->shaftOmegaRadS[1], 4.0f, 0.02f );
		// Under constant torque balance with low acceleration, transmitted torque tracks eta * N * tau_in
		// closely
		CHECK( st->transmittedOutputTorqueNm > 170.0f && st->transmittedOutputTorqueNm < 190.0f );
		CHECK( st->outputPowerW > 0.0f && st->outputPowerW <= st->inputPowerW * 0.93f );
	}

	// 5B: Pulley / Belt drive normal traction & Capstan slip limit
	{
		BeltDriveSpec bs{};
		auto h = world.createBeltDrive( bs );
		CHECK( h.valid() );
		const float expectedCapstan = evaluateCapstanBeltTorqueLimit( bs.beltPretensionN, bs.beltFrictionMu,
																	  bs.wrapAngleRad, bs.driverRadiusM );
		CHECK( expectedCapstan > 20.0f );

		// Light load: driven tracks driver * (r1 / r2) without gross slip
		CHECK( world.setBeltDriveControls( h, { 15.0f, 25.0f } ) );
		for ( int i = 0; i < 240; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* stLight = world.beltDriveState( h );
		CHECK( !stLight->slipping );
		CHECK( stLight->drivenOmegaRadS > 5.0f );
		CHECK_NEAR( stLight->driverOmegaRadS / stLight->drivenOmegaRadS, bs.drivenRadiusM / bs.driverRadiusM,
					0.25f );

		// Overload torque exceeding Capstan limit -> belt slips and caps transmitted driver torque
		CHECK( world.setBeltDriveControls( h, { 120.0f, 260.0f } ) );
		for ( int i = 0; i < 120; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* stSlip = world.beltDriveState( h );
		CHECK( stSlip->slipping );
		CHECK( std::fabs( stSlip->transmittedDriverTorqueNm ) <= stSlip->maxCapstanTorqueNm + 1.0e-3f );
	}

	// 5C: Cable winch / crane lift, holding brake & tension limit
	{
		CableWinchSpec ws{};
		auto h = world.createCableWinch( ws );
		CHECK( h.valid() );
		const float loadWeight = ws.loadMassKg * cfg.gravityMps2;

		// Hoist 500 kg load upward
		CHECK( world.setCableWinchControls( h, { 1500.0f, 0.0f } ) );
		for ( int i = 0; i < 240; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const float liftedHeight = world.cableWinchState( h )->loadHeightM;
		CHECK( liftedHeight > 4.8f );

		// Engage holding brake with motor off -> load stays stationary
		CHECK( world.setCableWinchControls( h, { 0.0f, 1.0f } ) );
		for ( int i = 0; i < 240; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* stHeld = world.cableWinchState( h );
		CHECK( stHeld->brakeHolding );
		CHECK_NEAR( stHeld->loadHeightM, liftedHeight, 0.04f );
		CHECK( std::fabs( stHeld->loadVelMps ) < 0.03f );
		CHECK_NEAR( stHeld->cableTensionN, loadWeight, loadWeight * 0.03f );

		// Excessive stall pull triggers tension limit clamp
		CableWinchSpec overloadSpec = ws;
		overloadSpec.maxTensionN = 6000.0f;
		overloadSpec.drumViscousDampingNmS = 20.0f;
		auto hOver = world.createCableWinch( overloadSpec );
		CHECK( world.setCableWinchControls( hOver, { 4000.0f, 0.0f } ) );
		bool hitLimit = false;
		for ( int i = 0; i < 120; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
			const auto* sOver = world.cableWinchState( hOver );
			CHECK( sOver->cableTensionN <= overloadSpec.maxTensionN + 1.0e-2f );
			if ( sOver->tensionLimitActive ) {
				hitLimit = true;
			}
		}
		CHECK( hitLimit );
	}

	// 5D: Hydraulic & Pneumatic linear pistons lifting vertical mass
	{
		LinearPistonSpec hyd{};
		hyd.fluidKind = kPistonFluidHydraulic;
		auto hHyd = world.createLinearPiston( hyd );
		CHECK( hHyd.valid() );
		CHECK( world.setLinearPistonControls( hHyd, { 1.0f, 0.0f } ) );
		for ( int i = 0; i < 360; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		const auto* stHyd = world.linearPistonState( hHyd );
		CHECK( stHyd->extensionM > 0.18f );
		CHECK( stHyd->outputForceN > hyd.loadMassKg * cfg.gravityMps2 * 0.95f );

		LinearPistonSpec pneu{};
		pneu.fluidKind = kPistonFluidPneumatic;
		pneu.supplyPressurePa = 8.0e5f; // 8 bar compressed air
		pneu.loadMassKg = 250.0f;
		pneu.viscousDampingNsM = 200.0f;
		auto hPneu = world.createLinearPiston( pneu );
		CHECK( world.setLinearPistonControls( hPneu, { 1.0f, 0.0f } ) );
		for ( int i = 0; i < 240; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
		}
		CHECK( world.linearPistonState( hPneu )->extensionM > 0.30f );
	}

	// 5E: Rotating flywheel energy storage & passive coast-down dissipation
	{
		FlywheelSpec fw{};
		fw.inertiaKgM2 = 5.0f;
		auto h = world.createFlywheel( fw, 100.0f );
		CHECK( h.valid() );
		CHECK_NEAR( world.flywheelState( h )->kineticEnergyJ, 25000.0f, 1.0e-2f );
		CHECK_NEAR( world.flywheelState( h )->angularMomentumKgM2S, 500.0f, 1.0e-2f );

		float prevEnergy = world.flywheelState( h )->kineticEnergyJ;
		for ( int i = 0; i < 240; ++i ) {
			world.stepFixed( cfg.fixedTimeStepSec );
			const float eNow = world.flywheelState( h )->kineticEnergyJ;
			CHECK( eNow <= prevEnergy + 1.0e-3f );
			prevEnergy = eNow;
		}
		CHECK( prevEnergy < 25000.0f );
		CHECK( world.verifyAllStatesFinite() );
	}
}

// ============================================================================
// Suite 6: Zero Steady-State Allocations, Determinism & Adversarial NaN Guard
// ============================================================================
void testZeroAllocDeterminismAndAdversarial( const VehicleAndMachineryDynamicsConfig& cfg ) {
	PhysicalFieldBus bus( PhysicalFieldBusConfig{} );
	ConstantWindProducer wind{};
	wind.velWorldMps = { -5.0f, 2.0f, 0.0f };
	CHECK( bus.velocityPressure().registerProducer( &ConstantWindProducer::sample, &wind ) !=
		   kInvalidProducerHandle );
	ConstantSurfaceLiquidProducer wet{};
	wet.sampleValue.filmThicknessMm = 0.6f;
	wet.sampleValue.poreSaturation01 = 0.5f;
	CHECK( bus.surfaceLiquid().registerProducer( &ConstantSurfaceLiquidProducer::sample, &wet ) !=
		   kInvalidProducerHandle );

	auto buildPopulatedWorld = [&]( VehicleAndMachineryWorld& w ) {
		w.initialize( cfg );
		w.attachPhysicalFieldBus( &bus );
		const auto hw = w.createWheeledVehicle( makeSportsSedanSpec() );
		const auto ht = w.createTrackedVehicle( makeArmoredTankSpec() );
		const auto ha = w.createFixedWing( makeLightTrainerAircraftSpec() );
		const auto hr = w.createRotorcraft( makeUtilityHelicopterSpec() );
		const auto hb = w.createWatercraft( makeHydrofoilCraftSpec() );
		const auto hg = w.createGearTrain( GearTrainSpec{} );
		const auto hbl = w.createBeltDrive( BeltDriveSpec{} );
		const auto hcw = w.createCableWinch( CableWinchSpec{} );
		const auto hp = w.createLinearPiston( LinearPistonSpec{} );
		const auto hfw = w.createFlywheel( FlywheelSpec{}, 50.0f );

		CHECK( w.setWheeledControls( hw, { 0.6f, 0.0f, 0.0f, 0.15f, 0.0f, 2 } ) );
		CHECK( w.setTrackedControls( ht, { 0.4f, 0.25f, 0.0f, false, 0.0f, 0.0f } ) );
		CHECK( w.setFixedWingControls( ha, { 0.71f, 0.05f, 0.02f, 0.0f, 0.0f } ) );
		CHECK( w.setRotorcraftControls( hr, { 0.53f, 0.05f, 0.0f, 0.0f, true } ) );
		CHECK( w.setWatercraftControls( hb, { 0.75f, 0.1f, 0.0f } ) );
		CHECK( w.setGearTrainControls( hg, { 40.0f, 120.0f } ) );
		CHECK( w.setBeltDriveControls( hbl, { 20.0f, 30.0f } ) );
		CHECK( w.setCableWinchControls( hcw, { 1200.0f, 0.0f } ) );
		CHECK( w.setLinearPistonControls( hp, { 0.8f, 0.0f } ) );
		CHECK( w.setFlywheelControls( hfw, { 10.0f } ) );
		return std::make_tuple( hw, ht, ha, hr, hb, hg );
	};

	VehicleAndMachineryWorld wA;
	const auto [hwA, htA, haA, hrA, hbA, hgA] = buildPopulatedWorld( wA );

	// Strictly 0 steady-state heap allocations over 240 steps with all 10 domains + PhysicalFieldBus active
	{
		ScopedZeroAllocProbe probe;
		for ( int i = 0; i < 240; ++i ) {
			(void)wA.step( cfg.fixedTimeStepSec );
		}
		CHECK( probe.allocations() == 0ull );
		CHECK( wA.verifyAllStatesFinite() );
	}

	// Bit-exact determinism replay
	VehicleAndMachineryWorld wB;
	const auto [hwB, htB, haB, hrB, hbB, hgB] = buildPopulatedWorld( wB );
	for ( int i = 0; i < 240; ++i ) {
		(void)wB.step( cfg.fixedTimeStepSec );
	}
	CHECK( wA.wheeledState( hwA )->body.positionM.x == wB.wheeledState( hwB )->body.positionM.x );
	CHECK( wA.trackedState( htA )->body.orientation.z == wB.trackedState( htB )->body.orientation.z );
	CHECK( wA.fixedWingState( haA )->body.positionM.z == wB.fixedWingState( haB )->body.positionM.z );
	CHECK( wA.rotorcraftState( hrA )->mainRotorThrustN == wB.rotorcraftState( hrB )->mainRotorThrustN );
	CHECK( wA.watercraftState( hbA )->hydrofoilLiftN == wB.watercraftState( hbB )->hydrofoilLiftN );
	CHECK( wA.gearTrainState( hgA )->shaftOmegaRadS[1] == wB.gearTrainState( hgB )->shaftOmegaRadS[1] );

	// Adversarial NaN / Inf / negative dt sanitization guard
	const float nanF = std::numeric_limits<float>::quiet_NaN();
	const float infF = std::numeric_limits<float>::infinity();
	CHECK( wA.setWheeledControls( hwA, { nanF, infF, -infF, nanF, nanF, -999 } ) );
	CHECK( wA.setTrackedControls( htA, { nanF, infF, nanF, false, nanF, infF } ) );
	CHECK( wA.setFixedWingControls( haA, { nanF, infF, -infF, nanF, nanF } ) );
	CHECK( wA.setRotorcraftControls( hrA, { nanF, infF, -infF, nanF, true } ) );
	CHECK( wA.setWatercraftControls( hbA, { nanF, infF, nanF } ) );
	CHECK( wA.setGearTrainControls( hgA, { nanF, infF } ) );

	CHECK( wA.step( nanF ) == 0u );
	CHECK( wA.step( -1.0f ) == 0u );
	(void)wA.step( 10.0f ); // huge dt clamped to maxSubstepsPerCall
	for ( int i = 0; i < 30; ++i ) {
		wA.stepFixed( cfg.fixedTimeStepSec );
	}
	CHECK( wA.verifyAllStatesFinite() );

	// Shutdown returns memory to 0 B
	wA.shutdown();
	CHECK( wA.allocatedBytes() == 0u );
	CHECK( !wA.isEnabled() );
}

} // namespace

int main() {
	@autoreleasepool {
		const VehicleAndMachineryDynamicsConfig cfg = testConfigAndZeroCostDisabled();
		testWheeledVehicles( cfg );
		testTrackedVehicles( cfg );
		testAviation( cfg );
		testWatercraft( cfg );
		testMechanicalMachinery( cfg );
		testZeroAllocDeterminismAndAdversarial( cfg );
	}
	if ( gFailures != 0 ) {
		std::cerr << "[VehicleAndMachineryTest] FAILED with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "[VehicleAndMachineryTest] ALL SUITES PASSED (0 failures).\n";
	return 0;
}
