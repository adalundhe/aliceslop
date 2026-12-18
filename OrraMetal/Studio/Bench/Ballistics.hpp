#pragma once

// External ballistics, Mach drag tables, Kingery-Bulmash blast overpressure/impulse,
// Mott fragmentation dispersion, and 3D compressible Euler shock propagation.

#include "Bench.hpp"
#include "Engine/Combat/Ballistics/BallisticsAndFirearms.hpp"
#include "Engine/Combat/Ballistics/ExplosionsAndFragmentation.hpp"
#include "Engine/Physics/Frontier/CompressibleBlastField.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace orra::bench {

class BallisticsLab final : public Lab {
public:
	~BallisticsLab() override {
		if ( windHandle_ != ::engine::core::fields::kInvalidProducerHandle ) {
			(void)bus_.velocityPressure().unregisterProducer( windHandle_ );
			windHandle_ = ::engine::core::fields::kInvalidProducerHandle;
		}
	}

	[[nodiscard]] Card card() const override {
		return { "ballistics", "Ballistics and blast",
				 "6-DOF exterior ballistics with Mach drag, Kingery-Bulmash blast waves, Mott "
				 "fragmentation and 3D MUSCL-KT compressible shock propagation.",
				 "OrraMetal/Engine/Combat/Ballistics/BallisticsAndFirearms.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.choice( "caliber", caliber_,
					  { "pistol_9mm", "carbine_556", "rifle_308", "sniper_338", "hmg_50bmg",
						"musket_flintlock", "longbow" },
					  "Firearm or bow preset providing projectile mass, diameter and drag standard." );
		knobs.number( "muzzleVelMps", muzzleVel_, 40., 1400., "Launch muzzle velocity in metres a second." );
		knobs.number( "crosswindMps", crosswind_, -30., 30.,
					  "Steady crosswind speed in metres a second coupled via PhysicalFieldBus." );
		knobs.number( "elevationDeg", elevationDeg_, -2., 15., "Muzzle elevation angle in degrees." );
		knobs.number( "chargeMassKg", chargeMass_, .1, 500., "TNT-equivalent explosive charge mass in kg." );
		knobs.number( "casingMassKg", casingMass_, 0., 100.,
					  "Fragmenting steel casing mass in kg for Gurney/Mott dispersion." );
		knobs.number( "standoffM", standoffM_, 1., 60.,
					  "Standoff distance in metres for blast overpressure and impulse evaluation." );
	}

	void changed() override {
		if ( !initialized_ ) {
			reset();
			return;
		}
		if ( caliber_ != lastCaliber_ ) {
			lastCaliber_ = caliber_;
			muzzleVel_ = double( presetSpec( caliber_ ).cartridge.muzzleVelMps );
		}
		evaluateDragAndBlastCurves();
		runTrajectory();
	}

	void results( Json& out ) const override {
		Json charts =
			Json::array()
				.push( chart( "Ballistic trajectory and drop", "Range m", "Height m",
							  { trajHeightCurve_, trajDriftCurve_ } ) )
				.push( chart( "Mach drag coefficient", "Mach", "Cd", { dragCurve_ } ) )
				.push( chart( "Kingery-Bulmash blast vs standoff", "Standoff m", "kPa / kPa*ms",
							  { blastPressureCurve_, blastImpulseCurve_ } ) );

		out.set( "shotsFired", shotsFired_ )
			.set( "detonations", detonations_ )
			.set( "flightTimeSec", rounded( flightTimeSec_, 1000. ) )
			.set( "impactRangeM", rounded( impactRangeM_, 10. ) )
			.set( "dropAt200mCm", rounded( dropAt200mM_ * 100., 10. ) )
			.set( "windDriftAt200mCm", rounded( driftAt200mM_ * 100., 10. ) )
			.set( "terminalSpeedMps", rounded( terminalSpeedMps_, 10. ) )
			.set( "terminalEnergyJ", rounded( terminalEnergyJ_, 10. ) )
			.set( "standoffOverpressureKpa", rounded( double( standoffSample_.incidentOverpressurePa ) * 1.e-3, 100. ) )
			.set( "standoffReflectedKpa", rounded( double( standoffSample_.reflectedOverpressurePa ) * 1.e-3, 100. ) )
			.set( "standoffImpulsePaS", rounded( standoffSample_.specificImpulsePaS, 100. ) )
			.set( "standoffArrivalMs", rounded( double( standoffSample_.arrivalTimeSec ) * 1000., 100. ) )
			.set( "standoffSplDb", rounded( standoffSample_.soundSplDb, 10. ) )
			.set( "gurneyVelocityMps", rounded( lastDet_.gurneyVelocityMps, 10. ) )
			.set( "mottMuSqrtKg", rounded( lastDet_.mottMuSqrtKg, 1.e5 ) )
			.set( "fragmentsSpawned", lastDet_.fragmentsSpawned )
			.set( "fragmentMassConservedKg", rounded( lastDet_.totalSpawnedFragmentMassKg, 1000. ) )
			.set( "fragmentMinMassG", rounded( fragMinMassKg_ * 1000., 100. ) )
			.set( "fragmentMaxMassG", rounded( fragMaxMassKg_ * 1000., 100. ) )
			.set( "craterRadiusM", rounded( lastDet_.crater.apparentRadiusM, 100. ) )
			.set( "craterDepthM", rounded( lastDet_.crater.apparentDepthM, 100. ) )
			.set( "eulerPeakOverpressureKpa", rounded( double( eulerDamage_.peakOverpressurePa ) * 1.e-3, 100. ) )
			.set( "eulerPositiveImpulsePaS", rounded( eulerDamage_.positiveImpulsePaS, 100. ) )
			.set( "eulerGlassShattered", eulerDamage_.glassShattered )
			.set( "eulerStructuralDamaged", eulerDamage_.structuralDamaged )
			.set( "charts", std::move( charts ) )
			.set( "figure", rangeFigure() );
	}

	void actions( Registry& methods, const std::string& owner ) override {
		methods.add( Method{ owner + ".fire", "Fires a fresh 6-DOF projectile and traces its trajectory.",
							 Access::Write, schema::nothing(), schema::any(), [this]( const Json&, Call& ) {
								 runTrajectory();
								 return remote::ok( state() );
							 } } );
		methods.add( Method{
			owner + ".detonate",
			"Detonates the configured charge, generating Mott shrapnel and stepping the 3D Euler blast grid.",
			Access::Write, schema::nothing(), schema::any(), [this]( const Json&, Call& ) {
				runDetonation();
				return remote::ok( state() );
			} } );
		methods.add( Method{ owner + ".reset", "Resets ballistics, explosions and Euler blast field.",
							 Access::Write, schema::nothing(), schema::any(), [this]( const Json&, Call& ) {
								 reset();
								 return remote::ok( state() );
							 } } );
	}

private:
	using BalEngine = ::engine::combat::ballistics::BallisticsEngine;
	using ExpEngine = ::engine::combat::ballistics::ExplosionEngine;
	using BlastSolver = ::engine::physics::frontier::CompressibleBlastFieldSolver;

	static bool windCallback( void* ctx, simd_float3,
							  ::engine::core::fields::VelocityPressureSample& out ) noexcept {
		const auto* self = static_cast<const BallisticsLab*>( ctx );
		if ( !self )
			return false;
		out = ::engine::core::fields::VelocityPressureSample{};
		out.velY = float( self->crosswind_ );
		out.densityKgM3 = 1.225f;
		out.temperatureK = 288.15f;
		out.mediumFlags = ::engine::core::fields::kMediumGas;
		return true;
	}

	[[nodiscard]] static ::engine::combat::ballistics::FirearmSpec presetSpec( std::string_view name ) noexcept {
		using namespace ::engine::combat::ballistics;
		const FirearmPresetId id =
			name == "pistol_9mm"		 ? FirearmPresetId::Pistol9mmSupersonic
			: name == "carbine_556"		 ? FirearmPresetId::Carbine556
			: name == "sniper_338"		 ? FirearmPresetId::Sniper338Lapua
			: name == "hmg_50bmg"		 ? FirearmPresetId::HeavyMachineGun50BMG
			: name == "musket_flintlock" ? FirearmPresetId::FlintlockMusket
			: name == "longbow"			 ? FirearmPresetId::EnglishLongbow
										 : FirearmPresetId::BoltAction308;
		return makeFirearmPreset( id );
	}

	void reset() {
		namespace bal = ::engine::combat::ballistics;
		namespace pf = ::engine::physics::frontier;

		if ( windHandle_ == ::engine::core::fields::kInvalidProducerHandle ) {
			::engine::core::fields::PhysicalFieldBusConfig bcfg{};
			bus_.initialize( bcfg );
			windHandle_ = bus_.velocityPressure().registerProducer( &BallisticsLab::windCallback, this );
		}

		bal::BallisticsAndFirearmsConfig bcfg{};
		bcfg.maxActiveProjectiles = 512u;
		bcfg.maxImpactEventsPerStep = 256u;
		bcfg.maxAcousticEventsPerStep = 256u;
		bal_.initialize( bcfg );

		bal::ExplosionsAndFragmentationConfig ecfg{};
		ecfg.maxActiveExplosions = 16u;
		ecfg.maxRegisteredHazards = 16u;
		ecfg.maxShrapnelPerDetonation = 256u;
		exp_.initialize( ecfg );

		pf::CompressibleBlastFieldConfig ccfg{};
		ccfg.gridDimX = 16u;
		ccfg.gridDimY = 12u;
		ccfg.gridDimZ = 10u;
		ccfg.gridDxM = 0.5f;
		ccfg.maxObstacles = 8u;
		ccfg.maxProbes = 16u;
		blast_.init( ccfg, pf::BlastVec3{ -4.f, -3.f, 0.f } );

		shotsFired_ = 0u;
		detonations_ = 0u;
		lastCaliber_ = caliber_;
		initialized_ = true;

		evaluateDragAndBlastCurves();
		runTrajectory();
		runDetonation();
	}

	void runTrajectory() {
		namespace bal = ::engine::combat::ballistics;
		bal_.resetSimulation();
		bal::FirearmSpec spec = presetSpec( caliber_ );
		spec.cartridge.muzzleVelMps = float( muzzleVel_ );
		spec.panIgnitionDelayMinSec = 0.f;
		spec.panIgnitionDelayMaxSec = 0.f;
		spec.baseMisfireProb = 0.f;
		spec.baseDispersionMoa = 0.f;

		bal::WeaponRuntimeState wstate{};
		wstate.ammoInMagazine = 10u;
		const float elevRad = float( elevationDeg_ * M_PI / 180. );
		const simd_float3 muzzle{ 0.f, 0.f, 1.5f };
		const simd_float3 aim{ std::cos( elevRad ), 0.f, std::sin( elevRad ) };
		const auto fireRes = bal_.triggerWeapon( spec, wstate, muzzle, aim, &bus_ );
		if ( !fireRes.launchedImmediately )
			return;
		++shotsFired_;

		trajHeightCurve_ = Curve{ "Height (m)", {}, "first" };
		trajDriftCurve_ = Curve{ "Crosswind drift (m)", {}, "second" };
		trajHeightCurve_.points.push_back( { 0., 1.5 } );
		trajDriftCurve_.points.push_back( { 0., 0. } );

		flightTimeSec_ = 0.;
		impactRangeM_ = 0.;
		dropAt200mM_ = 0.;
		driftAt200mM_ = 0.;
		terminalSpeedMps_ = muzzleVel_;
		terminalEnergyJ_ = 0.5 * double( spec.cartridge.massKg ) * muzzleVel_ * muzzleVel_;
		bool recorded200 = false;

		constexpr float dt = 1.f / 240.f;
		for ( int step = 0; step < 600 && bal_.activeProjectileCount() > 0u; ++step ) {
			bal_.step( dt, &bus_ );
			if ( bal_.activeProjectileCount() == 0u )
				break;
			const auto& p = bal_.activeProjectiles().front();
			const double speed =
				std::sqrt( double( p.velX ) * p.velX + double( p.velY ) * p.velY + double( p.velZ ) * p.velZ );
			flightTimeSec_ = double( p.ageSec );
			impactRangeM_ = double( p.posX );
			terminalSpeedMps_ = speed;
			terminalEnergyJ_ = 0.5 * double( p.massKg ) * speed * speed;
			if ( !recorded200 && p.posX >= 200.f ) {
				recorded200 = true;
				dropAt200mM_ = double( p.posZ ) - 1.5;
				driftAt200mM_ = double( p.posY );
			}
			if ( step % 6 == 0 || p.posZ <= 0.f || p.posX >= 450.f ) {
				trajHeightCurve_.points.push_back( { double( p.posX ), double( p.posZ ) } );
				trajDriftCurve_.points.push_back( { double( p.posX ), double( p.posY ) } );
			}
			if ( p.posZ <= 0.f || p.posX >= 450.f )
				break;
		}
	}

	void runDetonation() {
		namespace bal = ::engine::combat::ballistics;
		namespace pf = ::engine::physics::frontier;

		bal::BallisticsAndFirearmsConfig fcfg{};
		fcfg.maxActiveProjectiles = 256u;
		bal::BallisticsEngine fragSink( fcfg );

		exp_.resetSimulation();
		bal::DetonationDesc d{};
		d.posM = simd_float3{ 0.f, 0.f, 0.5f };
		d.dir = simd_float3{ 0.f, 0.f, 1.f };
		d.regime = bal::kExplosiveTNT;
		d.casingGeometry = casingMass_ > 0.01 ? bal::kCasingCylindricalShell : bal::kCasingBareCharge;
		d.craterMedium = bal::kCraterLooseSoil;
		d.chargeMassKg = float( chargeMass_ );
		d.casingMassKg = float( casingMass_ );
		d.requestedFragmentCount = casingMass_ > 0.01 ? 128u : 0u;
		d.deterministicSeed = 2026u + uint32_t( detonations_ );
		lastDet_ = exp_.detonate( d, &fragSink, nullptr );
		++detonations_;

		fragMinMassKg_ = 0.;
		fragMaxMassKg_ = 0.;
		if ( fragSink.activeProjectileCount() > 0u ) {
			fragMinMassKg_ = 1.e9;
			for ( const auto& frag : fragSink.activeProjectiles() ) {
				fragMinMassKg_ = std::min( fragMinMassKg_, double( frag.massKg ) );
				fragMaxMassKg_ = std::max( fragMaxMassKg_, double( frag.massKg ) );
			}
		}

		// Run compact 3D MUSCL-KT Euler blast solver with a blast-deflector wall inside the grid.
		blast_.reset();
		const std::array<pf::BlastObstacleGpu, 1> walls{
			pf::makeBlastBoxObstacle( pf::BlastVec3{ 1.5f, 0.f, 1.5f }, pf::BlastVec3{ 0.35f, 1.5f, 1.5f }, 1.f )
		};
		blast_.setObstacles( walls );
		const float peakCorePa = float( std::clamp( 2.5e5 * std::cbrt( chargeMass_ ), 8.e4, 2.5e6 ) );
		blast_.injectDetonation(
			pf::makeBlastDetonation( pf::BlastVec3{ -1.5f, 0.f, 1.5f }, 0.85f, peakCorePa, 1800.f, 120.f ) );
		(void)blast_.stepCpu( 0.004f, 1u );
		const auto probe = blast_.samplePoint( pf::BlastVec3{ 0.5f, 0.f, 1.5f } );
		eulerDamage_ = pf::assessBlastDamage( probe, blast_.config() );

		evaluateDragAndBlastCurves();
	}

	void evaluateDragAndBlastCurves() {
		namespace bal = ::engine::combat::ballistics;
		const auto spec = presetSpec( caliber_ );
		dragCurve_ = Curve{ "Drag Cd(Mach)", {}, "first" };
		for ( int i = 1; i <= 40; ++i ) {
			const float m = float( i ) * 0.1f;
			dragCurve_.points.push_back(
				{ double( m ), double( bal::evalDragCoefficientCd( uint32_t( spec.cartridge.dragModel ), m ) ) } );
		}

		bal::ExplosionEventGpu ev{};
		ev.posZ = 0.5f;
		ev.chargeMassKg = float( chargeMass_ );
		ev.ambientPressurePa = bal::kExpStdAtmPa;
		ev.regimeId = bal::kExplosiveTNT;
		ev.casingGeometry = bal::kCasingBareCharge;

		blastPressureCurve_ = Curve{ "Peak overpressure (kPa)", {}, "red" };
		blastImpulseCurve_ = Curve{ "Specific impulse (kPa*ms)", {}, "blue" };
		for ( int r = 2; r <= 50; r += 2 ) {
			bal::BlastQueryPointGpu q{};
			q.posX = float( r );
			q.posZ = 0.5f;
			const auto s = bal::evalExplosionBlastAtPoint( ev, q, 340.29f, bal::kExpWaterSoundSpeedMps );
			blastPressureCurve_.points.push_back( { double( r ), double( s.incidentOverpressurePa ) * 1.e-3 } );
			blastImpulseCurve_.points.push_back( { double( r ), double( s.specificImpulsePaS ) } );
		}

		bal::BlastQueryPointGpu sq{};
		sq.posX = float( standoffM_ );
		sq.posZ = 0.5f;
		standoffSample_ = bal::evalExplosionBlastAtPoint( ev, sq, 340.29f, bal::kExpWaterSoundSpeedMps );
	}

	[[nodiscard]] Json rangeFigure() const {
		Figure fig( "m" );
		fig.box( "ground", { 0., -2. }, { std::max( impactRangeM_, 100. ), 0. } );
		if ( trajHeightCurve_.points.size() > 1 )
			fig.line( "first", trajHeightCurve_.points, "Trajectory" );
		fig.dot( "second", { 0., 1.5 }, "Muzzle" ).dot( "third", { standoffM_, 0.5 }, "Blast probe" );
		return std::move( fig ).json();
	}

	std::string caliber_ = "rifle_308", lastCaliber_ = "rifle_308";
	double muzzleVel_ = 840., crosswind_ = 6., elevationDeg_ = .5, chargeMass_ = 5., casingMass_ = 8.,
		   standoffM_ = 10.;
	bool initialized_ = false;
	uint64_t shotsFired_ = 0u, detonations_ = 0u;

	::engine::core::fields::PhysicalFieldBus bus_{};
	::engine::core::fields::ProducerHandle windHandle_ = ::engine::core::fields::kInvalidProducerHandle;
	BalEngine bal_{};
	ExpEngine exp_{};
	BlastSolver blast_{};

	Curve trajHeightCurve_{ "Height (m)", {} };
	Curve trajDriftCurve_{ "Crosswind drift (m)", {} };
	Curve dragCurve_{ "Drag Cd(Mach)", {} };
	Curve blastPressureCurve_{ "Peak overpressure (kPa)", {} };
	Curve blastImpulseCurve_{ "Specific impulse (kPa*ms)", {} };

	double flightTimeSec_ = 0., impactRangeM_ = 0., dropAt200mM_ = 0., driftAt200mM_ = 0.,
		   terminalSpeedMps_ = 0., terminalEnergyJ_ = 0., fragMinMassKg_ = 0., fragMaxMassKg_ = 0.;
	::engine::combat::ballistics::BlastSampleGpu standoffSample_{};
	::engine::combat::ballistics::DetonationResult lastDet_{};
	::engine::physics::frontier::BlastDamageAssessment eulerDamage_{};
};

} // namespace orra::bench
