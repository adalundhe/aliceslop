#include "Game/AI/EncounterBridge.hpp"
#include "Game/AI/Generated/OrraEncounterHtn.hpp"
#include "Engine/AI/HTN/Trace.hpp"
#include "Engine/AI/HTN/WorldState.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Graphs/Generated/Canopy.hpp"
#include "Game/Graphs/Generated/CarryChange.hpp"
#include "Game/Graphs/Generated/CombatCover.hpp"
#include "Game/Graphs/Generated/DirectSky.hpp"
#include "Game/Graphs/Generated/DisplayResponse.hpp"
#include "Game/Graphs/Generated/EffortExpression.hpp"
#include "Game/Graphs/Generated/EvasionLoad.hpp"
#include "Game/Graphs/Generated/FibreProfile.hpp"
#include "Game/Graphs/Generated/GrainCapture.hpp"
#include "Game/Graphs/Generated/Gust.hpp"
#include "Game/Graphs/Generated/ReplyBell.hpp"
#include "Engine/Graph/HotReload.hpp"
#include "Engine/Graph/Spring.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <new>
#include <sstream>
#include <string>
#include <tuple>
#include <unistd.h>
#include <vector>

namespace {
thread_local uint64_t gAllocCalls = 0u;
}

void* operator new( std::size_t size ) {
	++gAllocCalls;
	if ( void* p = std::malloc( size ? size : 1u ) )
		return p;
	throw std::bad_alloc();
}

void* operator new( std::size_t size, std::align_val_t al ) {
	++gAllocCalls;
	const std::size_t align = std::max<std::size_t>( static_cast<std::size_t>( al ), sizeof( void* ) );
	void* p = nullptr;
	if ( ::posix_memalign( &p, align, size ? size : 1u ) == 0 && p != nullptr )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::ecs;
namespace fx = engine::fx;
namespace events = engine::events;
namespace tick = engine::tick;

bool nearF( float a, float b, float eps = 1e-5f ) noexcept {
	return std::fabs( a - b ) <= eps;
}

bool nearF3( simd_float3 a, simd_float3 b, float eps = 1e-5f ) noexcept {
	return nearF( a.x, b.x, eps ) && nearF( a.y, b.y, eps ) && nearF( a.z, b.z, eps );
}

std::string readTextIfPresent( const std::filesystem::path& path ) {
	std::ifstream file( path );
	if ( !file )
		return {};
	std::ostringstream ss;
	ss << file.rdbuf();
	return ss.str();
}

// ============================================================================
// 1. NodeGraph Optimizer (Constant Folding, CSE, DCE), NEON 4-Wide Batch,
//    Forward-Mode AD (Dual<float>/Dual3), and fx::Effect Parity
// ============================================================================

void testNodeGraphOptimizerBatchAndDual() {
	using namespace engine::graph;
	using namespace orra::graph;

	// --- FibreProfile: Constant folding of f0 IOR chain + NEON batch + Dual AD ---
	{
		constexpr float kExpectedF0 =
			( ( 1.55f - 1.0f ) / ( 1.55f + 1.0f ) ) * ( ( 1.55f - 1.0f ) / ( 1.55f + 1.0f ) );
		std::array<FibreProfile::Inputs, 37> inputs{};
		for ( size_t i = 0; i < inputs.size(); ++i ) {
			inputs[i] = FibreProfile::Inputs{
				0.2f + float( i ) * 0.45f,
				-0.95f + 1.9f * ( float( i ) / float( inputs.size() - 1u ) ),
				0.05f + 0.9f * ( float( ( i * 7u ) % inputs.size() ) / float( inputs.size() ) ),
			};
		}

		// Verify inspect() is bit-exact with evaluate() and f0 matches constant folded value.
		for ( const auto& in : inputs ) {
			FibreProfile::Trace tr{};
			const auto direct = FibreProfile::evaluate( in );
			const auto inspected = FibreProfile::inspect( in, tr );
			assert( direct.sigma == inspected.sigma );
			assert( direct.moment == inspected.moment );
			assert( direct.f0 == inspected.f0 );
			assert( nearF( direct.f0, kExpectedF0, 1e-6f ) );
			assert( tr.normalReturn == direct.f0 );

			auto effRes = FibreProfile::asEffect( in ).run( fx::Unit{} );
			assert( effRes && effRes.value().sigma == direct.sigma && effRes.value().moment == direct.moment &&
					effRes.value().f0 == direct.f0 );
		}

		// Verify 4-wide NEON/SIMD evaluateBatch across every remainder class (0, 1, 2, 3, 4, 5, 7, 16, 37).
		const std::array<size_t, 9> counts{ 0u, 1u, 2u, 3u, 4u, 5u, 7u, 16u, 37u };
		std::array<FibreProfile::Outputs, 37> batchOut{};
		gAllocCalls = 0u;
		for ( size_t n : counts ) {
			FibreProfile::evaluateBatch( inputs.data(), batchOut.data(), n );
			for ( size_t i = 0; i < n; ++i ) {
				const auto ref = FibreProfile::evaluate( inputs[i] );
				assert( nearF( batchOut[i].sigma, ref.sigma, 1e-5f ) );
				assert( nearF( batchOut[i].moment, ref.moment, 1e-5f ) );
				assert( nearF( batchOut[i].f0, ref.f0, 1e-6f ) );
			}
		}
		assert( gAllocCalls == 0u );

		// Forward-mode AD (Dual<float>) exact analytical derivatives vs central finite differences.
		const FibreProfile::Inputs probe{ 4.2f, 0.35f, 0.45f };
		constexpr float h = 1e-3f;
		gAllocCalls = 0u;
		{
			auto dIn = FibreProfile::DualInputs::fromPrimal( probe );
			dIn.pixelsPerMm.d = 1.0f;
			const auto dOut = FibreProfile::evaluateDual( dIn );
			const auto pPlus =
				FibreProfile::evaluate( { probe.pixelsPerMm + h, probe.coordinate, probe.loose } );
			const auto pMinus =
				FibreProfile::evaluate( { probe.pixelsPerMm - h, probe.coordinate, probe.loose } );
			const float fdSigma = ( pPlus.sigma - pMinus.sigma ) / ( 2.0f * h );
			const float fdMoment = ( pPlus.moment - pMinus.moment ) / ( 2.0f * h );
			assert( nearF( dOut.sigma.v, FibreProfile::evaluate( probe ).sigma, 1e-6f ) );
			assert( nearF( dOut.sigma.d, fdSigma, 5e-4f ) );
			assert( nearF( dOut.moment.d, fdMoment, 5e-4f ) );
			assert( dOut.f0.d == 0.0f );
		}
		{
			auto dIn = FibreProfile::DualInputs::fromPrimal( probe );
			dIn.coordinate.d = 1.0f;
			const auto dOut = FibreProfile::evaluateDual( dIn );
			const auto pPlus =
				FibreProfile::evaluate( { probe.pixelsPerMm, probe.coordinate + h, probe.loose } );
			const auto pMinus =
				FibreProfile::evaluate( { probe.pixelsPerMm, probe.coordinate - h, probe.loose } );
			const float fdMoment = ( pPlus.moment - pMinus.moment ) / ( 2.0f * h );
			assert( nearF( dOut.moment.d, fdMoment, 5e-4f ) );
			assert( dOut.f0.d == 0.0f );
		}
		{
			auto dIn = FibreProfile::DualInputs::fromPrimal( probe );
			dIn.loose.d = 1.0f;
			const auto dOut = FibreProfile::evaluateDual( dIn );
			const auto pPlus =
				FibreProfile::evaluate( { probe.pixelsPerMm, probe.coordinate, probe.loose + h } );
			const auto pMinus =
				FibreProfile::evaluate( { probe.pixelsPerMm, probe.coordinate, probe.loose - h } );
			const float fdSigma = ( pPlus.sigma - pMinus.sigma ) / ( 2.0f * h );
			assert( nearF( dOut.sigma.d, fdSigma, 5e-4f ) );
			assert( dOut.f0.d == 0.0f );
		}
		assert( gAllocCalls == 0u );

		// Inspect generated FibreProfile.metal to verify IOR chain constant-folded to a single literal.
		const std::string metalSrc = readTextIfPresent( "OrraMetal/Game/Graphs/Generated/FibreProfile.metal" );
		if ( !metalSrc.empty() ) {
			assert( metalSrc.find( "0.04652056" ) != std::string::npos );
			assert( metalSrc.find( "v_contrast" ) == std::string::npos );
			assert( metalSrc.find( "v_sumIor" ) == std::string::npos );
			assert( metalSrc.find( "v_normalReturn" ) == std::string::npos );
		}
	}

	// --- CarryChange: CSE duplicate elimination + precomputed smoothstep + Dual AD ---
	{
		std::array<CarryChange::Inputs, 19> inputs{};
		std::array<CarryChange::Outputs, 19> batchOut{};
		for ( size_t i = 0; i < inputs.size(); ++i ) {
			inputs[i] = CarryChange::Inputs{ float( i ) / float( inputs.size() - 1u ), ( i & 1u ) != 0u };
		}
		gAllocCalls = 0u;
		CarryChange::evaluateBatch( inputs.data(), batchOut.data(), inputs.size() );
		for ( size_t i = 0; i < inputs.size(); ++i ) {
			CarryChange::Trace tr{};
			const auto direct = CarryChange::evaluate( inputs[i] );
			const auto inspected = CarryChange::inspect( inputs[i], tr );
			assert( direct.carry == inspected.carry && direct.balance == inspected.balance );
			assert( tr.carryBRelease == tr.balanceBRelease );
			assert( nearF( batchOut[i].aim, direct.aim, 1e-5f ) );
			assert( nearF( batchOut[i].carry, direct.carry, 1e-5f ) );
			assert( nearF( batchOut[i].balance, direct.balance, 1e-5f ) );
			assert( nearF( batchOut[i].leave, direct.leave, 1e-5f ) );
		}
		// Smoothstep AD check at interior phase
		{
			const CarryChange::Inputs probe{ 0.37f, true };
			constexpr float h = 1e-3f;
			auto dIn = CarryChange::DualInputs::fromPrimal( probe );
			dIn.phase.d = 1.0f;
			const auto dOut = CarryChange::evaluateDual( dIn );
			const auto pPlus = CarryChange::evaluate( { probe.phase + h, probe.drawing } );
			const auto pMinus = CarryChange::evaluate( { probe.phase - h, probe.drawing } );
			assert( nearF( dOut.carry.d, ( pPlus.carry - pMinus.carry ) / ( 2.0f * h ), 2e-3f ) );
			assert( nearF( dOut.balance.d, ( pPlus.balance - pMinus.balance ) / ( 2.0f * h ), 2e-3f ) );
		}
		assert( gAllocCalls == 0u );

		// Confirm CSE removed duplicate v_balanceBRelease while preserving trace->balanceBRelease.
		const std::string carrySrc = readTextIfPresent( "OrraMetal/Game/Graphs/Generated/CarryChange.hpp" );
		if ( !carrySrc.empty() ) {
			assert( carrySrc.find( "const float v_balanceBRelease =" ) == std::string::npos );
			assert( carrySrc.find( "trace->balanceBRelease = v_carryBRelease;" ) != std::string::npos );
		}
	}

	// --- DirectSky & DisplayResponse: Native float3 SIMD + 4-wide NEON batch + Dual3 AD ---
	{
		std::array<DirectSky::Inputs, 13> skyIn{};
		std::array<DirectSky::Outputs, 13> skyOut{};
		for ( size_t i = 0; i < skyIn.size(); ++i ) {
			const float u = float( i ) / 12.0f;
			skyIn[i] = DirectSky::Inputs{
				0.2f + 0.7f * u,
				0.15f + 0.6f * u,
				0.1f * u,
				0.2f * ( 1.0f - u ),
				simd_float3{ 0.08f, 0.12f, 0.22f },
				simd_float3{ 0.95f, 0.55f, 0.25f },
				simd_float3{ 1.0f, 0.97f, 0.92f },
				0.65f,
				0.55f,
				0.40f,
				0.35f,
				0.20f,
			};
		}
		gAllocCalls = 0u;
		DirectSky::evaluateBatch( skyIn.data(), skyOut.data(), skyIn.size() );
		for ( size_t i = 0; i < skyIn.size(); ++i ) {
			DirectSky::Trace tr{};
			const auto direct = DirectSky::evaluate( skyIn[i] );
			const auto inspected = DirectSky::inspect( skyIn[i], tr );
			assert( simd_all( direct.direct == inspected.direct ) );
			assert( direct.cloud == inspected.cloud && direct.exposure == inspected.exposure );
			assert( nearF3( skyOut[i].direct, direct.direct, 1e-5f ) );
			assert( nearF( skyOut[i].cloud, direct.cloud, 1e-5f ) );
			assert( nearF( skyOut[i].exposure, direct.exposure, 1e-5f ) );
		}
		// Dual3 Jacobian wrt elevation
		{
			const auto probe = skyIn[6];
			constexpr float h = 1e-3f;
			auto dIn = DirectSky::DualInputs::fromPrimal( probe );
			dIn.elevation.d = 1.0f;
			const auto dOut = DirectSky::evaluateDual( dIn );
			auto pPlusIn = probe;
			auto pMinusIn = probe;
			pPlusIn.elevation += h;
			pMinusIn.elevation -= h;
			const auto pPlus = DirectSky::evaluate( pPlusIn );
			const auto pMinus = DirectSky::evaluate( pMinusIn );
			const simd_float3 fdDirect = ( pPlus.direct - pMinus.direct ) / ( 2.0f * h );
			assert( nearF3( dOut.direct.d, fdDirect, 2e-3f ) );
			assert( nearF( dOut.exposure.d, ( pPlus.exposure - pMinus.exposure ) / ( 2.0f * h ), 2e-3f ) );
		}
		assert( gAllocCalls == 0u );

		// DisplayResponse Dual3 + 4-wide batch
		std::array<DisplayResponse::Inputs, 11> drIn{};
		std::array<DisplayResponse::Outputs, 11> drOut{};
		for ( size_t i = 0; i < drIn.size(); ++i ) {
			const float s = 0.05f + 0.35f * float( i );
			drIn[i] = DisplayResponse::Inputs{ simd_float3{ s * 1.2f, s * 0.85f, s * 0.45f } };
		}
		gAllocCalls = 0u;
		DisplayResponse::evaluateBatch( drIn.data(), drOut.data(), drIn.size() );
		for ( size_t i = 0; i < drIn.size(); ++i ) {
			const auto ref = DisplayResponse::evaluate( drIn[i] );
			assert( nearF3( drOut[i].linearRgb, ref.linearRgb, 1e-5f ) );
		}
		{
			const DisplayResponse::Inputs probe{ simd_float3{ 0.65f, 0.40f, 0.25f } };
			constexpr float h = 1e-3f;
			auto dIn = DisplayResponse::DualInputs::fromPrimal( probe );
			dIn.radiance.d = simd_float3{ 1.0f, 0.0f, 0.0f };
			const auto dOut = DisplayResponse::evaluateDual( dIn );
			const auto pPlus = DisplayResponse::evaluate( { probe.radiance + simd_float3{ h, 0.0f, 0.0f } } );
			const auto pMinus = DisplayResponse::evaluate( { probe.radiance - simd_float3{ h, 0.0f, 0.0f } } );
			const simd_float3 fd = ( pPlus.linearRgb - pMinus.linearRgb ) / ( 2.0f * h );
			assert( nearF3( dOut.linearRgb.d, fd, 2e-3f ) );
		}
		assert( gAllocCalls == 0u );
	}

	// --- EffortExpression: Stateful Blend<2> batch + StateSnapshot export/import ---
	{
		EffortExpression::State st{};
		assert( st.set( EffortExpression::Event::resist, 1.0f ) );
		assert( st.set( EffortExpression::Event::carry, 0.75f ) );
		assert( st.advance( 0.03f ) );

		std::array<EffortExpression::Inputs, 9> in{};
		std::array<EffortExpression::State, 9> states{};
		std::array<EffortExpression::Outputs, 9> outShared{};
		std::array<EffortExpression::Outputs, 9> outPerLane{};
		for ( size_t i = 0; i < in.size(); ++i ) {
			const float u = 0.1f + 0.08f * float( i );
			in[i] = EffortExpression::Inputs{ u, 0.5f, 0.3f, 0.2f, 0.4f, 0.6f, 0.2f, 0.1f, 0.5f, 0.7f, 0.3f };
			states[i] = st;
		}
		gAllocCalls = 0u;
		EffortExpression::evaluateBatch( in.data(), st, outShared.data(), in.size() );
		EffortExpression::evaluateBatch( in.data(), states.data(), outPerLane.data(), in.size() );
		for ( size_t i = 0; i < in.size(); ++i ) {
			const auto ref = EffortExpression::evaluate( in[i], st );
			assert( nearF( outShared[i].resolve, ref.resolve, 1e-5f ) );
			assert( nearF( outShared[i].exhale, ref.exhale, 1e-5f ) );
			assert( nearF( outPerLane[i].resolve, ref.resolve, 1e-5f ) );
			assert( nearF( outPerLane[i].worry, ref.worry, 1e-5f ) );
		}
		StateSnapshot snap{};
		st.exportSnapshot( snap );
		assert( snap.valid() && snap.blendCount == 2u );
		EffortExpression::State restored{};
		assert( restored.importSnapshot( snap ) == 2u );
		const auto before = EffortExpression::evaluate( in[0], st );
		const auto after = EffortExpression::evaluate( in[0], restored );
		assert( nearF( before.resolve, after.resolve, 1e-4f ) );
		assert( nearF( before.seal, after.seal, 1e-4f ) );
		assert( gAllocCalls == 0u );

		// Regression: Blend<2> staggered-elapsed importSnapshot must preserve independent per-layer
		// elapsed times without snapping either layer to max(elapsed).
		{
			EffortExpression::State staggered{};
			assert( staggered.set( EffortExpression::Event::resist, 1.0f ) );
			assert( staggered.advance( 0.02f ) );
			assert( staggered.set( EffortExpression::Event::carry, 0.75f ) );
			assert( staggered.advance( 0.01f ) ); // resist elapsed=0.03s/0.044s, carry elapsed=0.01s/0.065s

			StateSnapshot stagSnap{};
			staggered.exportSnapshot( stagSnap );
			assert( stagSnap.valid() && stagSnap.blendCount == 2u );

			EffortExpression::State restoredStag{};
			gAllocCalls = 0u;
			assert( restoredStag.importSnapshot( stagSnap ) == 2u );
			assert( restoredStag.levels.weight<0>() == staggered.levels.weight<0>() );
			assert( restoredStag.levels.weight<1>() == staggered.levels.weight<1>() );
			assert( restoredStag.moving() &&
					restoredStag.levels.transitions() == staggered.levels.transitions() );

			// Advance both by 0.015s: layer 0 finishes (0.045 >= 0.044) while layer 1 stays mid-flight (0.025 <
			// 0.065).
			assert( staggered.advance( 0.015f ) );
			assert( restoredStag.advance( 0.015f ) );
			assert( nearF( restoredStag.levels.weight<0>(), staggered.levels.weight<0>(), 1e-6f ) );
			assert( nearF( restoredStag.levels.weight<1>(), staggered.levels.weight<1>(), 1e-6f ) );
			assert( restoredStag.levels.transitions() == staggered.levels.transitions() );
			assert( restoredStag.levels.transitions() == 0b10u );

			const auto refOut = EffortExpression::evaluate( in[0], staggered );
			const auto restOut = EffortExpression::evaluate( in[0], restoredStag );
			assert( nearF( restOut.resolve, refOut.resolve, 1e-6f ) );
			assert( nearF( restOut.seal, refOut.seal, 1e-6f ) );
			assert( nearF( restOut.worry, refOut.worry, 1e-6f ) );
			assert( nearF( restOut.exhale, refOut.exhale, 1e-6f ) );
			assert( gAllocCalls == 0u );
		}
	}

	// --- True 8-Wide SoA Batch + Pure Inline NEON Transcendentals (exp, pow, sin) + Bool/Stateful SoA ---
	{
		constexpr size_t kN = 37u;
		const std::array<size_t, 10> counts{ 0u, 1u, 3u, 4u, 7u, 8u, 9u, 15u, 16u, kN };

		// FibreProfile SoA
		{
			std::array<float, kN> ppm{}, coord{}, loose{}, oSig{}, oMom{}, oF0{};
			for ( size_t i = 0; i < kN; ++i ) {
				ppm[i] = 0.2f + float( i ) * 0.45f;
				coord[i] = -0.95f + 1.9f * ( float( i ) / float( kN - 1u ) );
				loose[i] = 0.05f + 0.9f * ( float( ( i * 7u ) % kN ) / float( kN ) );
			}
			FibreProfile::InputsSoA inSoa{ ppm.data(), coord.data(), loose.data() };
			FibreProfile::OutputsSoA outSoa{ oSig.data(), oMom.data(), oF0.data() };
			gAllocCalls = 0u;
			for ( size_t n : counts ) {
				FibreProfile::evaluateBatchSoA( inSoa, outSoa, n );
				for ( size_t i = 0; i < n; ++i ) {
					const auto ref = FibreProfile::evaluate( { ppm[i], coord[i], loose[i] } );
					assert( nearF( oSig[i], ref.sigma, 1e-5f ) );
					assert( nearF( oMom[i], ref.moment, 1e-5f ) );
					assert( nearF( oF0[i], ref.f0, 1e-6f ) );
				}
			}
			assert( gAllocCalls == 0u );
		}

		// Canopy AoS + SoA (inline NEON exp)
		{
			std::array<Canopy::Inputs, kN> aosIn{};
			std::array<Canopy::Outputs, kN> aosOut{};
			std::array<float, kN> perp{}, maxB{}, invG{}, still{}, outAng{};
			for ( size_t i = 0; i < kN; ++i ) {
				perp[i] = ( i == 0u ) ? 0.0f : ( i == 1u ? 0.005f : ( 0.2f + float( i ) * 0.42f ) );
				maxB[i] = 0.65f + 0.01f * float( i );
				invG[i] = 0.30f + 0.015f * float( i % 7u );
				still[i] = 0.15f;
				aosIn[i] = Canopy::Inputs{ perp[i], maxB[i], invG[i], still[i] };
			}
			Canopy::InputsSoA inSoa{ perp.data(), maxB.data(), invG.data(), still.data() };
			Canopy::OutputsSoA outSoa{ outAng.data() };
			gAllocCalls = 0u;
			for ( size_t n : counts ) {
				Canopy::evaluateBatch( aosIn.data(), aosOut.data(), n );
				Canopy::evaluateBatchSoA( inSoa, outSoa, n );
				for ( size_t i = 0; i < n; ++i ) {
					const auto ref = Canopy::evaluate( aosIn[i] );
					assert( nearF( aosOut[i].angleRadians, ref.angleRadians, 1e-5f ) );
					assert( nearF( outAng[i], ref.angleRadians, 1e-5f ) );
				}
			}
			assert( gAllocCalls == 0u );
		}

		// DirectSky SoA (float3 + smoothstep)
		{
			std::array<float, kN> day{}, elev{}, prec{}, mist{}, lx{}, ly{}, lz{}, lsx{}, lsy{}, lsz{}, hsx{},
				hsy{}, hsz{}, closs{}, wcov{}, hcov{}, dcomp{}, zcomp{}, dx{}, dy{}, dz{}, cloud{}, expOut{};
			for ( size_t i = 0; i < kN; ++i ) {
				const float u = float( i ) / float( kN - 1u );
				day[i] = 0.15f + 0.8f * u;
				elev[i] = 0.10f + 0.75f * u;
				prec[i] = 0.25f * u;
				mist[i] = 0.30f * ( 1.0f - u );
				lx[i] = 0.08f;
				ly[i] = 0.12f;
				lz[i] = 0.22f;
				lsx[i] = 0.95f;
				lsy[i] = 0.55f;
				lsz[i] = 0.25f;
				hsx[i] = 1.0f;
				hsy[i] = 0.97f;
				hsz[i] = 0.92f;
				closs[i] = 0.65f;
				wcov[i] = 0.55f;
				hcov[i] = 0.40f;
				dcomp[i] = 0.35f;
				zcomp[i] = 0.20f;
			}
			DirectSky::InputsSoA inSoa{ day.data(),	 elev.data(),  prec.data(), mist.data(),  lx.data(),
										ly.data(),	 lz.data(),	   lsx.data(),	lsy.data(),	  lsz.data(),
										hsx.data(),	 hsy.data(),   hsz.data(),	closs.data(), wcov.data(),
										hcov.data(), dcomp.data(), zcomp.data() };
			DirectSky::OutputsSoA outSoa{ dx.data(), dy.data(), dz.data(), cloud.data(), expOut.data() };
			gAllocCalls = 0u;
			for ( size_t n : counts ) {
				DirectSky::evaluateBatchSoA( inSoa, outSoa, n );
				for ( size_t i = 0; i < n; ++i ) {
					const auto ref = DirectSky::evaluate(
						{ day[i], elev[i], prec[i], mist[i], simd_float3{ lx[i], ly[i], lz[i] },
						  simd_float3{ lsx[i], lsy[i], lsz[i] }, simd_float3{ hsx[i], hsy[i], hsz[i] },
						  closs[i], wcov[i], hcov[i], dcomp[i], zcomp[i] } );
					assert( nearF3( simd_float3{ dx[i], dy[i], dz[i] }, ref.direct, 1e-5f ) );
					assert( nearF( cloud[i], ref.cloud, 1e-5f ) );
					assert( nearF( expOut[i], ref.exposure, 1e-5f ) );
				}
			}
			assert( gAllocCalls == 0u );
		}

		// DisplayResponse SoA (float3 + shared-divisor reciprocal CSE)
		{
			std::array<float, kN> rx{}, ry{}, rz{}, ox{}, oy{}, oz{};
			for ( size_t i = 0; i < kN; ++i ) {
				const float s = 0.04f + 0.18f * float( i );
				rx[i] = s * 1.25f;
				ry[i] = s * 0.85f;
				rz[i] = s * 0.40f;
			}
			DisplayResponse::InputsSoA inSoa{ rx.data(), ry.data(), rz.data() };
			DisplayResponse::OutputsSoA outSoa{ ox.data(), oy.data(), oz.data() };
			gAllocCalls = 0u;
			for ( size_t n : counts ) {
				DisplayResponse::evaluateBatchSoA( inSoa, outSoa, n );
				for ( size_t i = 0; i < n; ++i ) {
					const auto ref = DisplayResponse::evaluate( { simd_float3{ rx[i], ry[i], rz[i] } } );
					assert( nearF3( simd_float3{ ox[i], oy[i], oz[i] }, ref.linearRgb, 1e-5f ) );
				}
			}
			assert( gAllocCalls == 0u );
		}

		// GrainCapture AoS + SoA (inline NEON pow = exp + log)
		{
			std::array<GrainCapture::Inputs, kN> aosIn{};
			std::array<GrainCapture::Outputs, kN> aosOut{};
			std::array<float, kN> relR{}, cap{}, wBind{}, wet{}, close{}, slip{}, obliq{}, ret{}, thr{};
			for ( size_t i = 0; i < kN; ++i ) {
				relR[i] = 0.08f + 0.14f * float( i );
				cap[i] = 0.50f + 0.08f * float( i % 9u );
				wBind[i] = 1.6f;
				wet[i] = float( i ) / float( kN - 1u );
				close[i] = 0.1f + 0.06f * float( i );
				slip[i] = 0.05f + 0.04f * float( i % 11u );
				obliq[i] = 0.35f;
				aosIn[i] =
					GrainCapture::Inputs{ relR[i], cap[i], wBind[i], wet[i], close[i], slip[i], obliq[i] };
			}
			GrainCapture::InputsSoA inSoa{ relR.data(),	 cap.data(),  wBind.data(), wet.data(),
										   close.data(), slip.data(), obliq.data() };
			GrainCapture::OutputsSoA outSoa{ ret.data(), thr.data() };
			gAllocCalls = 0u;
			for ( size_t n : counts ) {
				GrainCapture::evaluateBatch( aosIn.data(), aosOut.data(), n );
				GrainCapture::evaluateBatchSoA( inSoa, outSoa, n );
				for ( size_t i = 0; i < n; ++i ) {
					const auto ref = GrainCapture::evaluate( aosIn[i] );
					assert( nearF( aosOut[i].retention, ref.retention, 1e-5f ) );
					assert( nearF( aosOut[i].thresholdMps, ref.thresholdMps, 1e-5f ) );
					assert( nearF( ret[i], ref.retention, 1e-5f ) );
					assert( nearF( thr[i], ref.thresholdMps, 1e-5f ) );
				}
			}
			assert( gAllocCalls == 0u );
		}

		// Gust AoS + SoA (inline NEON sin across multi-quadrant phase)
		{
			std::array<Gust::Inputs, kN> aosIn{};
			std::array<Gust::Outputs, kN> aosOut{};
			std::array<float, kN> str{}, ph{}, pk{}, down{}, cross{};
			for ( size_t i = 0; i < kN; ++i ) {
				str[i] = float( i ) / float( kN - 1u );
				ph[i] = -1.5f + 0.45f * float( i );
				pk[i] = 1.5f + 0.35f * float( i % 13u );
				aosIn[i] = Gust::Inputs{ str[i], ph[i], pk[i] };
			}
			Gust::InputsSoA inSoa{ str.data(), ph.data(), pk.data() };
			Gust::OutputsSoA outSoa{ down.data(), cross.data() };
			gAllocCalls = 0u;
			for ( size_t n : counts ) {
				Gust::evaluateBatch( aosIn.data(), aosOut.data(), n );
				Gust::evaluateBatchSoA( inSoa, outSoa, n );
				for ( size_t i = 0; i < n; ++i ) {
					const auto ref = Gust::evaluate( aosIn[i] );
					assert( nearF( aosOut[i].downwindMps, ref.downwindMps, 1e-5f ) );
					assert( nearF( aosOut[i].crosswindMps, ref.crosswindMps, 1e-5f ) );
					assert( nearF( down[i], ref.downwindMps, 1e-5f ) );
					assert( nearF( cross[i], ref.crosswindMps, 1e-5f ) );
				}
			}
			assert( gAllocCalls == 0u );
		}

		// CarryChange SoA (8-bool uint8_t loads + curveNeon)
		{
			std::array<float, kN> ph{};
			std::array<uint8_t, kN> draw{};
			std::array<float, kN> oAim{}, oTurn{}, oSettle{}, oCarry{}, oDock{}, oGrip{}, oLoad{}, oBal{},
				oNeck{}, oAlign{}, oTrail{}, oFind{}, oAttend{}, oLeave{};
			for ( size_t i = 0; i < kN; ++i ) {
				ph[i] = float( i ) / float( kN - 1u );
				draw[i] = static_cast<uint8_t>( i & 1u );
			}
			CarryChange::InputsSoA inSoa{ ph.data(), draw.data() };
			CarryChange::OutputsSoA outSoa{ oAim.data(),	oTurn.data(),  oSettle.data(), oCarry.data(),
											oDock.data(),	oGrip.data(),  oLoad.data(),   oBal.data(),
											oNeck.data(),	oAlign.data(), oTrail.data(),  oFind.data(),
											oAttend.data(), oLeave.data() };
			gAllocCalls = 0u;
			for ( size_t n : counts ) {
				CarryChange::evaluateBatchSoA( inSoa, outSoa, n );
				for ( size_t i = 0; i < n; ++i ) {
					const auto ref = CarryChange::evaluate( { ph[i], draw[i] != 0u } );
					assert( nearF( oAim[i], ref.aim, 1e-5f ) );
					assert( nearF( oCarry[i], ref.carry, 1e-5f ) );
					assert( nearF( oBal[i], ref.balance, 1e-5f ) );
					assert( nearF( oLeave[i], ref.leave, 1e-5f ) );
				}
			}
			assert( gAllocCalls == 0u );
		}

		// EffortExpression SoA (both shared State& and per-lane State*)
		{
			EffortExpression::State stShared{};
			assert( stShared.set( EffortExpression::Event::resist, 0.9f ) );
			assert( stShared.advance( 0.02f ) );
			assert( stShared.set( EffortExpression::Event::carry, 0.6f ) );
			assert( stShared.advance( 0.015f ) );

			std::array<EffortExpression::State, kN> stPer{};
			std::array<float, kN> iRes{}, iSeal{}, iWor{}, iExh{}, iGat{}, iAns{}, iFld{}, iSag{}, iSet{},
				iGrp{}, iRch{};
			std::array<float, kN> oRes{}, oSeal{}, oWor{}, oExh{};
			for ( size_t i = 0; i < kN; ++i ) {
				const float u = 0.05f + 0.024f * float( i );
				iRes[i] = u;
				iSeal[i] = 0.5f;
				iWor[i] = 0.3f;
				iExh[i] = 0.2f;
				iGat[i] = 0.4f;
				iAns[i] = 0.6f;
				iFld[i] = 0.2f;
				iSag[i] = 0.1f;
				iSet[i] = 0.5f;
				iGrp[i] = 0.7f;
				iRch[i] = 0.3f;
				stPer[i] = stShared;
				if ( i & 1u )
					(void)stPer[i].advance( 0.01f );
			}
			EffortExpression::InputsSoA inSoa{ iRes.data(), iSeal.data(), iWor.data(), iExh.data(),
											   iGat.data(), iAns.data(),  iFld.data(), iSag.data(),
											   iSet.data(), iGrp.data(),  iRch.data() };
			EffortExpression::OutputsSoA outSoa{ oRes.data(), oSeal.data(), oWor.data(), oExh.data() };
			gAllocCalls = 0u;
			for ( size_t n : counts ) {
				EffortExpression::evaluateBatchSoA( inSoa, stShared, outSoa, n );
				for ( size_t i = 0; i < n; ++i ) {
					const auto ref =
						EffortExpression::evaluate( { iRes[i], iSeal[i], iWor[i], iExh[i], iGat[i], iAns[i],
													  iFld[i], iSag[i], iSet[i], iGrp[i], iRch[i] },
													stShared );
					assert( nearF( oRes[i], ref.resolve, 1e-5f ) );
					assert( nearF( oExh[i], ref.exhale, 1e-5f ) );
				}
				EffortExpression::evaluateBatchSoA( inSoa, stPer.data(), outSoa, n );
				for ( size_t i = 0; i < n; ++i ) {
					const auto ref =
						EffortExpression::evaluate( { iRes[i], iSeal[i], iWor[i], iExh[i], iGat[i], iAns[i],
													  iFld[i], iSag[i], iSet[i], iGrp[i], iRch[i] },
													stPer[i] );
					assert( nearF( oRes[i], ref.resolve, 1e-5f ) );
					assert( nearF( oWor[i], ref.worry, 1e-5f ) );
				}
			}
			assert( gAllocCalls == 0u );
		}
	}

	std::printf(
		"[PASS] NodeGraph Optimizer (Fold/CSE/FMA/Rcp) + NEON 8-Wide SoA + Blend Restore + Dual AD\n" );
}

// ============================================================================
// 2. Analytical Matrix-Exponential Spring-Damper + State Migration
// ============================================================================

void testAnalyticalSprings() {
	using namespace engine::graph;

	gAllocCalls = 0u;

	// 2a. Critically damped analytical parity (zeta = 1.0)
	{
		constexpr float w = 12.0f;
		constexpr float dt = 0.125f;
		Spring<float> s( w, 1.0f, 0.0f );
		s.setTarget( 2.0f );
		s.impulse( 3.5f );
		const float y0 = s.position - s.target;
		const float v0 = s.velocity;
		s.advance( dt );

		const double e = std::exp( -double( w ) * double( dt ) );
		const double expectedY =
			e * ( double( y0 ) * ( 1.0 + double( w ) * double( dt ) ) + double( v0 ) * double( dt ) );
		const double expectedV = e * ( -double( y0 ) * double( w ) * double( w ) * double( dt ) +
									   double( v0 ) * ( 1.0 - double( w ) * double( dt ) ) );
		assert( nearF( s.position, float( 2.0 + expectedY ), 1e-5f ) );
		assert( nearF( s.velocity, float( expectedV ), 1e-4f ) );
	}

	// 2b. Underdamped overshoot + semigroup time-step invariance (1 big step == 50 small steps)
	for ( float zeta : { 0.25f, 1.0f, 2.5f } ) {
		Spring<float> big( 10.0f, zeta, 0.0f );
		Spring<float> fine( 10.0f, zeta, 0.0f );
		big.setTarget( 1.0f );
		fine.setTarget( 1.0f );
		big.advance( 0.5f );
		for ( int i = 0; i < 50; ++i )
			fine.advance( 0.01f );
		assert( nearF( big.position, fine.position, 1e-5f ) );
		assert( nearF( big.velocity, fine.velocity, 1e-4f ) );
	}
	{
		// Underdamped spring must overshoot target at half-period
		Spring<float> under( 10.0f, 0.25f, 0.0f );
		under.setTarget( 1.0f );
		const float tPeak = 3.14159265f / ( 10.0f * std::sqrt( 1.0f - 0.25f * 0.25f ) );
		under.advance( tPeak );
		assert( under.position > 1.3f );
		// Overdamped spring must stay monotone <= target
		Spring<float> over( 10.0f, 2.5f, 0.0f );
		over.setTarget( 1.0f );
		float prev = over.position;
		for ( int i = 0; i < 40; ++i ) {
			over.advance( 0.05f );
			assert( over.position >= prev - 1e-6f && over.position <= 1.0f + 1e-6f );
			prev = over.position;
		}
	}

	// 2c. Undamped harmonic oscillator energy conservation (zeta = 0)
	{
		Spring<float> harm( 6.0f, 0.0f, 1.0f );
		harm.setTarget( 0.0f );
		const double e0 = 0.5 * 36.0 * 1.0;
		for ( int i = 0; i < 1000; ++i )
			harm.advance( 0.01f );
		const double e1 = 0.5 * double( harm.velocity ) * double( harm.velocity ) +
						  0.5 * 36.0 * double( harm.position ) * double( harm.position );
		assert( std::fabs( e1 - e0 ) < 1e-3 );
	}

	// 2d. Unconditional stability across gigantic dt (zero Euler blowup!)
	for ( float zeta : { 0.15f, 1.0f, 4.0f } ) {
		for ( float hugeDt : { 10.0f, 1000.0f, 1e6f } ) {
			Spring<float> s( 15.0f, zeta, -5.0f );
			s.setTarget( 3.25f );
			s.impulse( 120.0f );
			s.advance( hugeDt );
			assert( std::isfinite( s.position ) && std::isfinite( s.velocity ) );
			assert( nearF( s.position, 3.25f, 1e-5f ) );
			assert( nearF( s.velocity, 0.0f, 1e-5f ) );
		}
	}

	// 2e. Spring<simd_float3> 3D vector spring
	{
		Spring<simd_float3> v3( 14.0f, 1.0f, simd_float3{ 0.f, 0.f, 0.f } );
		v3.setTarget( simd_float3{ 1.f, -2.f, 4.f } );
		v3.impulse( simd_float3{ 0.f, 3.f, -1.f } );
		v3.advance( 0.25f );
		assert( !v3.settled() );
		v3.advance( 4.0f );
		assert( v3.settled() && nearF3( v3.position, simd_float3{ 1.f, -2.f, 4.f }, 1e-4f ) );
	}

	// 2f. SpringBank<N> bitmask scheduling + migrateSpringBank across resized/reordered banks
	{
		constexpr std::array<uint64_t, 2> srcIds{ { fnv1a64( "recoil" ), fnv1a64( "sway" ) } };
		constexpr std::array<uint64_t, 3> dstIds{
			{ fnv1a64( "sway" ), fnv1a64( "newTilt" ), fnv1a64( "recoil" ) } };
		SpringBank<2> src(
			std::array<SpringBank<2>::Config, 2>{ { { 12.0f, 0.8f, 0.0f }, { 8.0f, 1.0f, 0.0f } } } );
		assert( !src.moving() && !src.advance( 0.016f ) );
		assert( src.set( 0u, 1.0f ) );
		assert( src.set( 1u, -0.5f ) );
		src.impulse( 0u, 2.5f );
		assert( src.moving() && src.activeMask() == 0b11u );
		assert( src.advance( 0.08f ) );

		SpringBank<3> dst( std::array<SpringBank<3>::Config, 3>{
			{ { 8.0f, 1.0f, 0.0f }, { 10.0f, 1.0f, 0.25f }, { 12.0f, 0.8f, 0.0f } } } );
		const size_t migrated = migrateSpringBank( src, srcIds, dst, dstIds );
		assert( migrated == 2u );
		// dst[0] == sway == src[1]; dst[1] == newTilt (untouched default 0.25); dst[2] == recoil == src[0]
		assert( dst.value( 0u ) == src.value( 1u ) && dst.velocity( 0u ) == src.velocity( 1u ) &&
				dst.target( 0u ) == src.target( 1u ) );
		assert( dst.value( 1u ) == 0.25f && dst.velocity( 1u ) == 0.0f );
		assert( dst.value( 2u ) == src.value( 0u ) && dst.velocity( 2u ) == src.velocity( 0u ) &&
				dst.target( 2u ) == src.target( 0u ) );
		// Settling clears active bits cleanly
		assert( dst.advance( 5.0f ) );
		assert( !dst.moving() && dst.activeMask() == 0u );
		// Compile-time indexed SpringBank<N> getters match runtime getters bit-for-bit
		assert( dst.value<0>() == dst.value( 0u ) && dst.velocity<0>() == dst.velocity( 0u ) &&
				dst.target<0>() == dst.target( 0u ) );
		assert( dst.value<1>() == dst.value( 1u ) && dst.value<2>() == dst.value( 2u ) );
	}

	// 2g. Spring<T> matrix-exponential coeff cache parity + configure() invalidation
	{
		constexpr float dt = 1.0f / 60.0f;
		Spring<float> cached( 10.0f, 0.7f, 0.0f );
		cached.setTarget( 1.0f );
		float refPos = 0.0f;
		float refVel = 0.0f;
		const SpringCoeffs refC = springMatrixExp( dt, 10.0f, 0.7f );
		for ( int i = 0; i < 20; ++i ) {
			cached.advance( dt );
			const float disp = refPos - 1.0f;
			const float nDisp = disp * refC.p0 + refVel * refC.p1;
			const float nVel = disp * refC.v0 + refVel * refC.v1;
			refPos = 1.0f + nDisp;
			refVel = nVel;
			assert( nearF( cached.position, refPos, 1e-6f ) );
			assert( nearF( cached.velocity, refVel, 1e-6f ) );
		}
		// Reconfigure mid-flight -> cache MUST invalidate immediately on the very next tick!
		// Drive back toward a fresh target so displacement is large on tick 1.
		cached.setTarget( 0.0f );
		Spring<float> fresh( 24.0f, 0.35f, cached.position );
		fresh.velocity = cached.velocity;
		fresh.setTarget( 0.0f );
		Spring<float> stale( 10.0f, 0.7f, cached.position );
		stale.velocity = cached.velocity;
		stale.setTarget( 0.0f );

		cached.configure( 24.0f, 0.35f );
		cached.advance( dt );
		fresh.advance( dt );
		stale.advance( dt );
		assert( nearF( cached.position, fresh.position, 1e-6f ) );
		assert( nearF( cached.velocity, fresh.velocity, 1e-6f ) );
		assert( std::fabs( cached.position - stale.position ) > 1e-3f );
	}
	assert( gAllocCalls == 0u );

	std::printf(
		"[PASS] Analytical Matrix-Exp Spring<float/simd_float3> (Coeff Cache) + SpringBank Migration\n" );
}

// ============================================================================
// 3. Production macOS .dylib Hot-Reloader + State-Preserving Migration
// ============================================================================

struct TempDirGuard {
	std::filesystem::path dir{};
	explicit TempDirGuard( std::filesystem::path p ) : dir( std::move( p ) ) {
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
		std::filesystem::create_directories( dir, ec );
	}
	~TempDirGuard() {
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
	}
};

void compileTestDylib( const std::filesystem::path& srcPath, const std::string& code,
					   const std::filesystem::path& outPath ) {
	{
		std::ofstream out( srcPath );
		assert( out.good() );
		out << code;
	}
	const std::string cmd =
		"xcrun clang -O2 -shared -fPIC \"" + srcPath.string() + "\" -o \"" + outPath.string() + "\"";
	const int rc = std::system( cmd.c_str() );
	assert( rc == 0 );
}

struct LiveSpringState {
	static constexpr std::array<uint64_t, 2> kHashes{
		{ engine::graph::fnv1a64( "recoil" ), engine::graph::fnv1a64( "sway" ) } };
	engine::graph::SpringBank<2> springs{ std::array<engine::graph::SpringBank<2>::Config, 2>{
		{ { 12.0f, 0.8f, 0.0f }, { 8.0f, 1.0f, 0.0f } } } };
	void exportSnapshot( engine::graph::StateSnapshot& out ) const noexcept {
		out = engine::graph::StateSnapshot{};
		springs.exportSnapshot( kHashes, out );
	}
	size_t importSnapshot( const engine::graph::StateSnapshot& in ) noexcept {
		return springs.importSnapshot( kHashes, in );
	}
};

void testHotReloadMacDylib() {
	using namespace engine::graph;

	std::error_code ec;
	const auto tmpBase = std::filesystem::temp_directory_path( ec );
	assert( !ec && !tmpBase.empty() );
	TempDirGuard guard( tmpBase / ( "orra_hotreload_test_" + std::to_string( ::getpid() ) ) );
	const auto stagingDir = guard.dir / "staging";

	struct TestIn {
		float x;
	};
	struct TestOut {
		float y;
	};
	constexpr Uuid kTestUuid{
		{ 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x01 } };
	constexpr uint64_t kTestSchema = 0xCAFEBABE12345678ULL;

	auto makeStatelessCode = []( uint32_t magic, uint32_t ver, uint8_t lastUuidByte, uint64_t schema,
								 size_t inSz, const char* formula ) {
		std::ostringstream os;
		os << "#include <stddef.h>\n#include <stdint.h>\n#include <stdbool.h>\n"
		   << "typedef struct { float x; } In;\ntypedef struct { float y; } Out;\n"
		   << "static const uint8_t kUuid[16] = "
			  "{0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff,"
		   << unsigned( lastUuidByte ) << "};\n"
		   << "uint32_t orra_graph_abi_magic(void) { return " << magic << "u; }\n"
		   << "uint32_t orra_graph_abi_version(void) { return " << ver << "u; }\n"
		   << "const uint8_t* orra_graph_uuid(void) { return kUuid; }\n"
		   << "uint64_t orra_graph_schema_hash(void) { return " << schema << "ULL; }\n"
		   << "void orra_graph_sizes(size_t* a, size_t* b, size_t* c) { *a=" << inSz
		   << "; *b=sizeof(Out); *c=0; }\n"
		   << "void orra_graph_eval(const void* vi, const void* vs, void* vo) {\n"
		   << "  (void)vs; const In* i=(const In*)vi; Out* o=(Out*)vo; float x=i->x; o->y = " << formula
		   << ";\n}\n"
		   << "void orra_graph_eval_batch(const void* vi, const void* vs, void* vo, size_t n) {\n"
		   << "  (void)vs; const In* i=(const In*)vi; Out* o=(Out*)vo;\n"
		   << "  for (size_t k=0; k<n; ++k) { float x=i[k].x; o[k].y = " << formula << "; }\n}\n";
		return os.str();
	};

	const auto v1Path = guard.dir / "v1.dylib";
	const auto v2Path = guard.dir / "v2.dylib";
	const auto badMagicPath = guard.dir / "bad_magic.dylib";
	const auto badUuidPath = guard.dir / "bad_uuid.dylib";
	const auto badSchemaPath = guard.dir / "bad_schema.dylib";
	const auto badSizesPath = guard.dir / "bad_sizes.dylib";
	const auto livePath = guard.dir / "live.dylib";

	compileTestDylib( guard.dir / "v1.c",
					  makeStatelessCode( kDylibAbiMagic, kDylibAbiVersion, 0x01, kTestSchema, sizeof( TestIn ),
										 "x * 2.0f + 1.0f" ),
					  v1Path );
	compileTestDylib( guard.dir / "v2.c",
					  makeStatelessCode( kDylibAbiMagic, kDylibAbiVersion, 0x01, kTestSchema, sizeof( TestIn ),
										 "x * 5.0f - 3.0f" ),
					  v2Path );
	compileTestDylib(
		guard.dir / "bad_magic.c",
		makeStatelessCode( 0xDEADBEEFu, kDylibAbiVersion, 0x01, kTestSchema, sizeof( TestIn ), "x" ),
		badMagicPath );
	compileTestDylib(
		guard.dir / "bad_uuid.c",
		makeStatelessCode( kDylibAbiMagic, kDylibAbiVersion, 0x99, kTestSchema, sizeof( TestIn ), "x" ),
		badUuidPath );
	compileTestDylib(
		guard.dir / "bad_schema.c",
		makeStatelessCode( kDylibAbiMagic, kDylibAbiVersion, 0x01, kTestSchema + 1ULL, sizeof( TestIn ), "x" ),
		badSchemaPath );
	compileTestDylib(
		guard.dir / "bad_sizes.c",
		makeStatelessCode( kDylibAbiMagic, kDylibAbiVersion, 0x01, kTestSchema, sizeof( TestIn ) + 8u, "x" ),
		badSizesPath );

	auto staticFallback = +[]( const TestIn& in ) -> TestOut { return { in.x * 10.0f }; };
	TypedGraphReloader<TestIn, TestOut> reloader( kTestUuid, kTestSchema, staticFallback, nullptr, stagingDir );

	// Before any dylib loads, static compiled-in fallback executes cleanly.
	assert( !reloader.loaded() && reloader.generation() == 0u );
	assert( nearF( reloader.evaluate( { 3.0f } ).y, 30.0f ) );

	// Load v1 via watched live.dylib
	std::filesystem::copy_file( v1Path, livePath, std::filesystem::copy_options::overwrite_existing );
	reloader.watch( livePath );
	auto st1 = reloader.pollAndReload();
	assert( st1 && st1.changed && st1.generation == 1u && reloader.loaded() );
	assert( nearF( reloader.evaluate( { 3.0f } ).y, 7.0f ) );
	{
		const std::array<TestIn, 4> bin{ TestIn{ 1.f }, TestIn{ 2.f }, TestIn{ 3.f }, TestIn{ 4.f } };
		std::array<TestOut, 4> bout{};
		reloader.evaluateBatch( bin.data(), bout.data(), 4u );
		assert( nearF( bout[0].y, 3.f ) && nearF( bout[3].y, 9.f ) );
	}

	// Unchanged poll is a fast no-op
	auto stSame = reloader.pollAndReload();
	assert( stSame && !stSame.changed && stSame.generation == 1u );

	// Overwrite THE EXACT SAME PATH live.dylib with v2 -> versioned staging copy defeats macOS dyld cache!
	std::filesystem::copy_file( v2Path, livePath, std::filesystem::copy_options::overwrite_existing );
	auto st2 = reloader.pollAndReload();
	assert( st2 && st2.changed && st2.generation == 2u );
	assert( nearF( reloader.evaluate( { 3.0f } ).y, 12.0f ) );

	// Adversarial rejection checks: prior valid v2 MUST remain live and untouched!
	assert( reloader.reloadFromDylib( guard.dir / "does_not_exist.dylib" ).error == ReloadError::FileMissing );
	assert( reloader.reloadFromDylib( badMagicPath ).error == ReloadError::AbiMagicMismatch );
	assert( reloader.reloadFromDylib( badUuidPath ).error == ReloadError::UuidMismatch );
	assert( reloader.reloadFromDylib( badSchemaPath ).error == ReloadError::SchemaMismatch );
	assert( reloader.reloadFromDylib( badSizesPath ).error == ReloadError::LayoutMismatch );
	assert( reloader.generation() == 2u && nearF( reloader.evaluate( { 3.0f } ).y, 12.0f ) );

	// pollJsonAndReload failure retains prior valid dylib cleanly
	const auto dummyJson = guard.dir / "dummy.json";
	{
		std::ofstream jf( dummyJson );
		jf << "{\"version\":1}\n";
	}
	auto stCompileFail = reloader.raw().pollJsonAndReload(
		dummyJson, livePath,
		[]( const std::filesystem::path&, const std::filesystem::path& ) { return false; } );
	assert( stCompileFail.error == ReloadError::CompileFailed );
	assert( reloader.generation() == 2u && nearF( reloader.evaluate( { 3.0f } ).y, 12.0f ) );

	// --- State-Preserving Live Reload Migration (Spring state survives without snapping!) ---
	constexpr uint64_t kStatefulSchema = 0x1122334455667788ULL;
	auto makeStatefulCpp = [&]( float gain ) {
		std::ostringstream os;
		os << "#include \"Engine/Graph/Spring.hpp\"\n"
		   << "#include <array>\n#include <cstddef>\n#include <cstdint>\n"
		   << "struct In { float x; };\nstruct Out { float y; };\n"
		   << "struct St {\n"
		   << "  static constexpr std::array<uint64_t, 2> kH{{::engine::graph::fnv1a64(\"recoil\"), "
			  "::engine::graph::fnv1a64(\"sway\")}};\n"
		   << "  ::engine::graph::SpringBank<2> springs{std::array<::engine::graph::SpringBank<2>::Config, "
			  "2>{{{12.0f,0.8f,0.0f},{8.0f,1.0f,0.0f}}}};\n"
		   << "};\n"
		   << "static const uint8_t kUuid[16] = "
			  "{0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff,0x02};\n"
		   << "extern \"C\" {\n"
		   << "__attribute__((visibility(\"default\"))) uint32_t orra_graph_abi_magic(void) { return "
		   << kDylibAbiMagic << "u; }\n"
		   << "__attribute__((visibility(\"default\"))) uint32_t orra_graph_abi_version(void) { return "
		   << kDylibAbiVersion << "u; }\n"
		   << "__attribute__((visibility(\"default\"))) const uint8_t* orra_graph_uuid(void) { return kUuid; "
			  "}\n"
		   << "__attribute__((visibility(\"default\"))) uint64_t orra_graph_schema_hash(void) { return "
		   << kStatefulSchema << "ULL; }\n"
		   << "__attribute__((visibility(\"default\"))) void orra_graph_sizes(size_t* a, size_t* b, size_t* c) "
			  "{ "
			  "*a=sizeof(In); *b=sizeof(Out); *c=sizeof(St); }\n"
		   << "__attribute__((visibility(\"default\"))) void orra_graph_eval(const void* vi, const void* vs, "
			  "void* "
			  "vo) {\n"
		   << "  const auto* i = static_cast<const In*>(vi); const auto* s = static_cast<const St*>(vs); auto* "
			  "o = "
			  "static_cast<Out*>(vo);\n"
		   << "  o->y = i->x + " << std::fixed << std::setprecision( 4 ) << gain
		   << "f * s->springs.value(0u) + s->springs.value(1u);\n}\n"
		   << "__attribute__((visibility(\"default\"))) bool orra_graph_export_state(const void* vs, void* "
			  "snap) {\n"
		   << "  auto* out = static_cast<::engine::graph::StateSnapshot*>(snap); *out = "
			  "::engine::graph::StateSnapshot{};\n"
		   << "  static_cast<const St*>(vs)->springs.exportSnapshot(St::kH, *out); return true;\n}\n"
		   << "__attribute__((visibility(\"default\"))) bool orra_graph_import_state(void* vs, const void* "
			  "snap) {\n"
		   << "  auto* dst = static_cast<St*>(vs); *dst = St{};\n"
		   << "  return dst->springs.importSnapshot(St::kH, *static_cast<const "
			  "::engine::graph::StateSnapshot*>(snap)) == 2u;\n}\n"
		   << "}\n";
		return os.str();
	};

	const std::string incDir =
		std::filesystem::exists( "OrraMetal/Engine/Graph/Spring.hpp" )
			? "OrraMetal"
			: ( std::filesystem::exists( "Engine/Graph/Spring.hpp" ) ? "." : "OrraMetal" );
	const auto stV1 = guard.dir / "stateful_v1.dylib";
	const auto stV2 = guard.dir / "stateful_v2.dylib";
	for ( const auto& [name, gain, outp] : std::array<std::tuple<const char*, float, std::filesystem::path>, 2>{
			  { { "st_v1.cpp", 2.0f, stV1 }, { "st_v2.cpp", 10.0f, stV2 } } } ) {
		const auto srcp = guard.dir / name;
		{
			std::ofstream f( srcp );
			f << makeStatefulCpp( gain );
		}
		const std::string cmd = "xcrun clang++ -std=c++20 -O2 -shared -fPIC -I\"" + incDir + "\" \"" +
								srcp.string() + "\" -o \"" + outp.string() + "\"";
		assert( std::system( cmd.c_str() ) == 0 );
	}

	constexpr Uuid kStatefulUuid{
		{ 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x02 } };
	auto stFallback = +[]( const TestIn& in, const LiveSpringState& s ) -> TestOut {
		return { in.x + s.springs.value( 0u ) };
	};
	TypedGraphReloader<TestIn, TestOut, LiveSpringState> stReloader( kStatefulUuid, kStatefulSchema, stFallback,
																	 nullptr, stagingDir );

	LiveSpringState liveState{};
	liveState.springs.set( 0u, 1.0f );
	liveState.springs.set( 1u, -0.5f );
	liveState.springs.impulse( 0u, 3.0f );
	liveState.springs.advance( 0.06f );
	const float savedPos0 = liveState.springs.value( 0u );
	const float savedVel0 = liveState.springs.velocity( 0u );
	const float savedPos1 = liveState.springs.value( 1u );
	assert( savedPos0 > 0.1f && savedVel0 != 0.0f );

	// Load stateful v1 preserving mid-flight spring position & velocity
	auto rState1 = stReloader.reloadPreservingState( stV1, liveState );
	assert( rState1 && rState1.stateMigrated );
	assert( liveState.springs.value( 0u ) == savedPos0 && liveState.springs.velocity( 0u ) == savedVel0 );
	assert( liveState.springs.value( 1u ) == savedPos1 );
	assert( nearF( stReloader.evaluate( { 1.0f }, liveState ).y, 1.0f + 2.0f * savedPos0 + savedPos1, 1e-5f ) );

	// Hot-reload to stateful v2: spring MUST keep exact mid-flight pos & vel (zero animation snap!)
	auto rState2 = stReloader.reloadPreservingState( stV2, liveState );
	assert( rState2 && rState2.stateMigrated && rState2.generation == 2u );
	assert( liveState.springs.value( 0u ) == savedPos0 && liveState.springs.velocity( 0u ) == savedVel0 );
	assert(
		nearF( stReloader.evaluate( { 1.0f }, liveState ).y, 1.0f + 10.0f * savedPos0 + savedPos1, 1e-5f ) );

	reloader.purgeRetired();
	stReloader.purgeRetired();
	assert( reloader.raw().retiredCount() == 0u && stReloader.raw().retiredCount() == 0u );

	std::printf(
		"[PASS] macOS Live .dylib Hot-Reload (Dyld Cache-Bust + ABI Verification + State Migration)\n" );
}

// ============================================================================
// 4. WorldState 3-Tier O(1) Relational Named-Tuple Index (Zero Allocations)
// ============================================================================

void testWorldStateRelationalIndex() {
	using namespace engine::ai::htn;
	using namespace orra::ai;

	gAllocCalls = 0u;
	WorldState ws{};
	assert( ws.totalFacts() == 0u );

	// Assert facts + duplicate suppression
	assert( OrraEncounter::assertCoverNode( ws, 11u, 101u, uint32_t( OrraEncounter::Symbol::CoverOpen ) ) );
	assert( !OrraEncounter::assertCoverNode( ws, 11u, 101u, uint32_t( OrraEncounter::Symbol::CoverOpen ) ) );
	assert( OrraEncounter::assertCoverNode( ws, 12u, 102u, uint32_t( OrraEncounter::Symbol::CoverOpen ) ) );
	assert( OrraEncounter::assertCoverNode( ws, 13u, 102u, uint32_t( OrraEncounter::Symbol::CoverTaken ) ) );
	assert( OrraEncounter::assertFlankSlot( ws, 1u, 1u, 101u, 0u ) );
	assert( OrraEncounter::assertFlankSlot( ws, 1u, 2u, 102u, 0u ) );
	assert( OrraEncounter::assertFlankSlot( ws, 2u, 3u, 103u, 0u ) );
	assert( ws.totalFacts() == 6u );

	// Tier 1: Exact O(1) hash lookup
	{
		auto cur = ws.openQuery( uint16_t( OrraEncounter::Relation::CoverNode ), 3u, 12u, 102u,
								 uint32_t( OrraEncounter::Symbol::CoverOpen ) );
		assert( cur.mode == QueryMode::Exact );
		std::array<uint32_t, 4> row{};
		assert( ws.next( cur, row ) && row[0] == 12u && row[1] == 102u );
		assert( !ws.next( cur, row ) );

		auto miss = ws.openQuery( uint16_t( OrraEncounter::Relation::CoverNode ), 3u, 12u, 102u,
								  uint32_t( OrraEncounter::Symbol::CoverTaken ) );
		assert( miss.mode == QueryMode::Exact && !ws.next( miss, row ) );
	}

	// Tier 2: O(1) primary-key (relation, field[0]) bucket lookup
	{
		auto cur = ws.openQuery( uint16_t( OrraEncounter::Relation::FlankSlot ), 4u, 1u, kAny, kAny, 0u );
		assert( cur.mode == QueryMode::KeyedIndex );
		std::array<uint32_t, 4> row{};
		uint32_t hits = 0u;
		while ( ws.next( cur, row ) ) {
			assert( row[0] == 1u && row[3] == 0u );
			++hits;
		}
		assert( hits == 2u );
	}

	// Tier 3: Relation bucket scan with arbitrary wildcard pattern (kAny, 102, CoverOpen)
	{
		auto cur = ws.openQuery( uint16_t( OrraEncounter::Relation::CoverNode ), 3u, kAny, 102u,
								 uint32_t( OrraEncounter::Symbol::CoverOpen ) );
		assert( cur.mode == QueryMode::RelationScan );
		std::array<uint32_t, 4> row{};
		assert( ws.next( cur, row ) && row[0] == 12u && row[1] == 102u );
		assert( !ws.next( cur, row ) );
	}

	// 400 assert/retract cycles triggering stack tombstone rehashing with 0 heap allocations
	for ( uint32_t iter = 0u; iter < 400u; ++iter ) {
		const uint32_t id = 1000u + iter;
		assert( OrraEncounter::assertZoneClear( ws, id ) );
		assert( ws.exists( uint16_t( OrraEncounter::Relation::ZoneClear ), 1u, id ) );
		assert( OrraEncounter::retractZoneClear( ws, id ) );
		assert( !ws.exists( uint16_t( OrraEncounter::Relation::ZoneClear ), 1u, id ) );
	}
	assert( ws.totalFacts() == 6u );

	// Dense SoA multi-chunk (>64 facts in 1 relation), NEON RelationScan ordering, and chunk compaction
	{
		WorldState dense{};
		constexpr uint16_t kCoverRel = uint16_t( OrraEncounter::Relation::CoverNode );
		constexpr uint32_t kOpen = uint32_t( OrraEncounter::Symbol::CoverOpen );
		constexpr uint32_t kTaken = uint32_t( OrraEncounter::Symbol::CoverTaken );

		// Insert 150 CoverNode facts spanning 3 dense 64-row chunks (64 + 64 + 22).
		std::array<uint32_t, 64> expectedOpen102{};
		size_t expectedCount = 0u;
		for ( uint32_t i = 0u; i < 150u; ++i ) {
			const uint32_t zone = 101u + ( i % 3u );
			const uint32_t state = ( ( i % 5u ) != 0u ) ? kOpen : kTaken;
			assert( OrraEncounter::assertCoverNode( dense, 500u + i, zone, state ) );
			if ( zone == 102u && state == kOpen )
				expectedOpen102[expectedCount++] = 500u + i;
		}
		assert( dense.totalFacts() == 150u );
		assert( dense.containsExact<3u>( kCoverRel, 501u, 102u, kOpen ) );
		assert( !dense.containsExact<3u>( kCoverRel, 501u, 102u, kTaken ) );

		// NEON RelationScan across all 3 chunks must yield exact matches in deterministic insertion order.
		{
			auto cur = dense.openQuery( kCoverRel, 3u, kAny, 102u, kOpen );
			assert( cur.mode == QueryMode::RelationScan );
			std::array<uint32_t, 4> row{};
			size_t seen = 0u;
			while ( dense.next( cur, row ) ) {
				assert( seen < expectedCount && row[0] == expectedOpen102[seen] && row[1] == 102u &&
						row[2] == kOpen );
				++seen;
			}
			assert( seen == expectedCount );
		}

		// Retract every odd-indexed fact (creating holes across all 3 chunks) and insert 120 new facts
		// to exercise single-chunk & full-chunk compaction while preserving insertion order.
		for ( uint32_t i = 1u; i < 150u; i += 2u ) {
			const uint32_t zone = 101u + ( i % 3u );
			const uint32_t state = ( ( i % 5u ) != 0u ) ? kOpen : kTaken;
			assert( OrraEncounter::retractCoverNode( dense, 500u + i, zone, state ) );
		}
		assert( dense.totalFacts() == 75u );
		for ( uint32_t i = 0u; i < 120u; ++i )
			assert( OrraEncounter::assertCoverNode( dense, 900u + i, 102u, kOpen ) );
		assert( dense.totalFacts() == 195u );

		auto cur = dense.openQuery( kCoverRel, 3u, kAny, 102u, kOpen );
		assert( cur.mode == QueryMode::RelationScan );
		std::array<uint32_t, 4> row{};
		uint32_t prevId = 0u;
		uint32_t totalOpen102 = 0u;
		while ( dense.next( cur, row ) ) {
			assert( row[0] > prevId && row[1] == 102u && row[2] == kOpen );
			prevId = row[0];
			++totalOpen102;
		}
		assert( totalOpen102 > 120u );
	}
	assert( gAllocCalls == 0u );

	std::printf(
		"[PASS] WorldState Dense SoA + CRC32 Hash + NEON RelationScan + Compaction (0 heap allocs)\n" );
}

// ============================================================================
// 5. Generated HTN Prolog-Style `goto` Backtracking, Utility + Hysteresis,
//    Byrd-Box Trace, and 1,000-Cycle Zero-Allocation Stress Test
// ============================================================================

void testHtnBacktrackingUtilityTraceZeroAlloc() {
	using namespace engine::ai::htn;
	using namespace orra::ai::OrraEncounter;

	// 5a. Downstream failure -> plan cursor rewind -> goto retry -> bind next tuple -> succeed!
	{
		WorldState world{};
		assertHasRole( world, 2u, uint32_t( Symbol::Flanker ) );
		assertThreatNear( world, 2u, 900u, uint32_t( Symbol::BandMid ) );

		// Slot 1 (Zone 101) has open cover 11, BUT Zone 101 is NOT clear -> CommitFlankApproach fails!
		assertFlankSlot( world, 1u, 1u, 101u, uint32_t( Symbol::SlotFree ) );
		assertSlotCoverLink( world, 1u, 11u );
		assertCoverNode( world, 11u, 101u, uint32_t( Symbol::CoverOpen ) );

		// Slot 2 (Zone 102) has open cover 12 AND Zone 102 IS clear -> backtracking MUST land here!
		assertFlankSlot( world, 1u, 2u, 102u, uint32_t( Symbol::SlotFree ) );
		assertSlotCoverLink( world, 2u, 12u );
		assertCoverNode( world, 12u, 102u, uint32_t( Symbol::CoverOpen ) );
		assertZoneClear( world, 102u );

		const uint64_t worldDigestBefore = world.digest();
		ByrdTrace trace{};
		Plan plan{};

		gAllocCalls = 0u;
		const bool ok = planAgentPlan( world, plan, 2u, 1u, 80u, &trace );
		assert( gAllocCalls == 0u );
		assert( ok );
		assert( world.digest() == worldDigestBefore ); // Strictly read-only!

		// Exact 4-step plan after rewinding the failed MoveToCover(11) attempt!
		assert( plan.size == 4u );
		assert( plan.steps[0].action == Action::MoveToCover && plan.steps[0].args[1] == 12u );
		assert( plan.steps[1].action == Action::MoveToSlot && plan.steps[1].args[1] == 2u );
		assert( plan.steps[2].action == Action::TelegraphStrike && plan.steps[2].args[1] == 900u );
		// Stateless future stamina propagation: 80 - 25 = 55 -> 55 - 15 = 40!
		assert( plan.steps[3].action == Action::ExecuteStrike && plan.steps[3].args[1] == 900u &&
				plan.steps[3].args[2] == 40u );

		// Verify Byrd-Box trace captured Call, Fail, Redo, Exit AND formats cleanly with 0 allocs!
		assert( trace.countPort( Port::Call ) > 0u );
		assert( trace.countPort( Port::Fail ) > 0u );
		assert( trace.countPort( Port::Redo ) > 0u );
		assert( trace.countPort( Port::Exit ) > 0u );

		std::array<char, 4096> ascii{};
		gAllocCalls = 0u;
		const size_t nChars = trace.format( ascii.data(), ascii.size() );
		assert( gAllocCalls == 0u && nChars > 32u );
		assert( std::strstr( ascii.data(), "REDO" ) != nullptr );
		assert( std::strstr( ascii.data(), "FlankViaCoverAndStrike" ) != nullptr );

		// 5b. Exhaust ALL flank slots -> fall through cleanly to Method 1 (FallbackCoverReposition)!
		retractZoneClear( world, 102u );
		assertCoverNode( world, 13u, 103u, uint32_t( Symbol::CoverOpen ) );
		assertZoneClear( world, 103u );

		trace.clear();
		gAllocCalls = 0u;
		assert( planAgentPlan( world, plan, 2u, 1u, 80u, &trace ) );
		assert( gAllocCalls == 0u );
		assert( plan.size == 2u );
		assert( plan.steps[0].action == Action::MoveToCover && plan.steps[0].args[1] == 13u );
		assert( plan.steps[1].action == Action::ScanSector && plan.steps[1].args[1] == 103u );
		assert( plan.chosenMethod[uint16_t( TaskId::ExecuteFlankManeuver )] == 1u );
	}

	// 5c. Utility-Weighted Dynamic Method Ordering + Hysteresis on ExecuteVanguardEngagement
	{
		WorldState world{};
		assertHasRole( world, 1u, uint32_t( Symbol::Vanguard ) );
		assertThreatNear( world, 1u, 900u, uint32_t( Symbol::BandClose ) );
		assertWeaponReady( world, 1u, uint32_t( Symbol::WeaponDrawn ) );
		assertWeaponReady( world, 1u, uint32_t( Symbol::WeaponParryReady ) );
		assertCoverNode( world, 11u, 101u, uint32_t( Symbol::CoverOpen ) );

		Plan plan{};
		gAllocCalls = 0u;

		// Low threat, fresh stamina -> Method 0 (PressCloseAttack)
		UtilityContext uLow{ 0.20f, 0.20f, 0.10f, 1.0f, uint32_t( Symbol::Vanguard ), 0xFFFFu };
		assert( planAgentPlan( world, plan, 1u, 1u, 80u, nullptr, &uLow ) );
		assert( plan.chosenMethod[uint16_t( TaskId::ExecuteVanguardEngagement )] == 0u );
		assert( plan.size == 2u && plan.steps[0].action == Action::TelegraphStrike &&
				plan.steps[1].action == Action::ExecuteStrike && plan.steps[1].args[2] == 50u );

		// High threat + crowding -> dynamically reorders to Method 1 (ParryHoldClose)
		UtilityContext uHigh{ 0.95f, 0.20f, 0.50f, 1.0f, uint32_t( Symbol::Vanguard ), 0xFFFFu };
		assert( planAgentPlan( world, plan, 1u, 1u, 80u, nullptr, &uHigh ) );
		assert( plan.chosenMethod[uint16_t( TaskId::ExecuteVanguardEngagement )] == 1u );
		assert( plan.size == 2u && plan.steps[0].action == Action::EnterParryGuard &&
				plan.steps[1].action == Action::ScanSector );

		// Borderline scores (M0=83 vs M1=78, diff=5 < hysteresis 15): previousMethod locks choice!
		UtilityContext uBorderA{ 0.60f, 0.20f, 0.30f, 1.0f, uint32_t( Symbol::Vanguard ), 0u };
		UtilityContext uBorderB{ 0.60f, 0.20f, 0.30f, 1.0f, uint32_t( Symbol::Vanguard ), 1u };
		assert( planAgentPlan( world, plan, 1u, 1u, 80u, nullptr, &uBorderA ) );
		assert( plan.chosenMethod[uint16_t( TaskId::ExecuteVanguardEngagement )] == 0u );
		assert( planAgentPlan( world, plan, 1u, 1u, 80u, nullptr, &uBorderB ) );
		assert( plan.chosenMethod[uint16_t( TaskId::ExecuteVanguardEngagement )] == 1u );

		// Exhausted stamina -> Method 3 (VanguardRetreatWhenExhausted)
		UtilityContext uExhausted{ 0.40f, 0.95f, 0.0f, 1.0f, uint32_t( Symbol::Vanguard ), 0xFFFFu };
		assert( planAgentPlan( world, plan, 1u, 1u, 10u, nullptr, &uExhausted ) );
		assert( plan.chosenMethod[uint16_t( TaskId::ExecuteVanguardEngagement )] == 3u );
		assert( plan.size == 1u && plan.steps[0].action == Action::RetreatToCover &&
				plan.steps[0].args[2] == 0u );
		assert( gAllocCalls == 0u );
	}

	// 5d. ZERO HEAP ALLOCATIONS verified across 1,000 dual-tier HTN planning cycles!
	{
		WorldState world{};
		assertAlertLevel( world, 1u, uint32_t( Symbol::AlertCombat ) );
		assertSquadMember( world, 1u, 1u );
		assertSquadMember( world, 1u, 2u );
		assertSquadMember( world, 1u, 3u );
		assertSquadMember( world, 1u, 4u );
		assertWeaponReady( world, 1u, uint32_t( Symbol::WeaponDrawn ) );
		assertHasRole( world, 2u, uint32_t( Symbol::Flanker ) );
		assertThreatNear( world, 2u, 900u, uint32_t( Symbol::BandMid ) );
		assertFlankSlot( world, 1u, 1u, 101u, uint32_t( Symbol::SlotFree ) );
		assertSlotCoverLink( world, 1u, 11u );
		assertCoverNode( world, 11u, 101u, uint32_t( Symbol::CoverOpen ) );
		assertFlankSlot( world, 1u, 2u, 102u, uint32_t( Symbol::SlotFree ) );
		assertSlotCoverLink( world, 2u, 12u );
		assertCoverNode( world, 12u, 102u, uint32_t( Symbol::CoverOpen ) );
		assertZoneClear( world, 102u );

		Plan herdPlan{};
		Plan agentPlan{};
		ByrdTrace trace{};
		gAllocCalls = 0u;
		for ( int i = 0; i < 500; ++i ) {
			trace.setEnabled( ( i & 1 ) == 0 );
			trace.clear();
			assert( planHerdPlan( world, herdPlan, 1u, 900u, &trace ) );
			assert( planAgentPlan( world, agentPlan, 2u, 1u, 80u, &trace ) );
		}
		assert( gAllocCalls == 0u );
	}

	std::printf(
		"[PASS] HTN Prolog goto Backtracking + Utility/Hysteresis + ByrdTrace + 1000-Cycle 0-Alloc\n" );
}

// ============================================================================
// 6. Incremental Subtree Plan Repair (Surgical Branch Re-Grounding)
// ============================================================================

void testIncrementalSubtreePlanRepair() {
	using namespace engine::ai::htn;
	using namespace orra::ai::OrraEncounter;

	WorldState world{};
	assertAlertLevel( world, 1u, uint32_t( Symbol::AlertCombat ) );
	assertSquadMember( world, 1u, 1u );
	assertSquadMember( world, 1u, 2u );
	assertSquadMember( world, 1u, 3u );
	assertSquadMember( world, 1u, 4u );
	assertWeaponReady( world, 1u, uint32_t( Symbol::WeaponDrawn ) );
	assertFlankSlot( world, 1u, 1u, 101u, uint32_t( Symbol::SlotFree ) ); // Zone 101 unclear
	assertFlankSlot( world, 1u, 2u, 102u, uint32_t( Symbol::SlotFree ) ); // Zone 102 clear
	assertZoneClear( world, 102u );

	Plan herdPlan{};
	assert( planHerdPlan( world, herdPlan, 1u, 900u ) );
	assert( herdPlan.size == 6u );
	assert( herdPlan.steps[0].action == Action::AssignRole && herdPlan.steps[0].args[1] == 1u );
	assert( herdPlan.steps[1].action == Action::AssignRole && herdPlan.steps[1].args[1] == 2u );
	assert( herdPlan.steps[2].action == Action::ReserveFlankSlot && herdPlan.steps[2].args[1] == 2u );
	assert( herdPlan.steps[3].action == Action::AssignRole && herdPlan.steps[3].args[1] == 3u );
	assert( herdPlan.steps[4].action == Action::AssignRole && herdPlan.steps[4].args[1] == 4u );
	assert( herdPlan.steps[5].action == Action::SignalAlert );

	const PlanStep savedVanguard = herdPlan.steps[0];
	const PlanStep savedSuppressor = herdPlan.steps[3];
	const PlanStep savedLookout = herdPlan.steps[4];
	const PlanStep savedSignal = herdPlan.steps[5];

	// Compromise Zone 102 and open Zone 104 with Slot 4 -> surgical repair MUST touch ONLY Flanker branch!
	retractZoneClear( world, 102u );
	assertFlankSlot( world, 1u, 4u, 104u, uint32_t( Symbol::SlotFree ) );
	assertZoneClear( world, 104u );

	ByrdTrace trace{};
	bool anyFailed = false;
	gAllocCalls = 0u;
	const uint32_t repaired1 = repairMatchingBranches( world, herdPlan, kAny, 102u, anyFailed, &trace );
	assert( gAllocCalls == 0u );
	assert( repaired1 == 1u && !anyFailed && herdPlan.repairCount == 1u );
	assert( herdPlan.size == 6u );
	// Sibling branches untouched bit-for-bit:
	assert( std::memcmp( &herdPlan.steps[0], &savedVanguard, sizeof( PlanStep ) ) == 0 );
	assert( std::memcmp( &herdPlan.steps[3], &savedSuppressor, sizeof( PlanStep ) ) == 0 );
	assert( std::memcmp( &herdPlan.steps[4], &savedLookout, sizeof( PlanStep ) ) == 0 );
	assert( std::memcmp( &herdPlan.steps[5], &savedSignal, sizeof( PlanStep ) ) == 0 );
	// Flanker branch surgically updated to Slot 4 in Zone 104:
	assert( herdPlan.steps[2].action == Action::ReserveFlankSlot && herdPlan.steps[2].args[1] == 4u );

	// Now compromise Zone 104 too (NO clear flank slots left): Flanker branch shrinks 2 -> 1 step (Suppressor)!
	retractZoneClear( world, 104u );
	gAllocCalls = 0u;
	const uint32_t repaired2 = repairMatchingBranches( world, herdPlan, kAny, 104u, anyFailed, &trace );
	assert( gAllocCalls == 0u );
	assert( repaired2 == 1u && !anyFailed && herdPlan.repairCount == 2u );
	assert( herdPlan.size == 5u );
	assert( herdPlan.steps[1].action == Action::AssignRole &&
			herdPlan.steps[1].args[2] == uint32_t( Symbol::Suppressor ) );
	// Tail steps shifted cleanly into [2..4] without losing any sibling steps!
	assert( std::memcmp( &herdPlan.steps[2], &savedSuppressor, sizeof( PlanStep ) ) == 0 );
	assert( std::memcmp( &herdPlan.steps[3], &savedLookout, sizeof( PlanStep ) ) == 0 );
	assert( std::memcmp( &herdPlan.steps[4], &savedSignal, sizeof( PlanStep ) ) == 0 );

	std::printf( "[PASS] Incremental Subtree Plan Repair (Same-Size + Shrinking Splice, 0 allocs)\n" );
}

// ============================================================================
// 7. Full Dual-Tier Herd -> Individual HTN -> NodeGraphs -> Entity::dispatch()
//    + Multi-Rate 20 Hz / 120 Hz Event-Driven SystemScheduler Integration
// ============================================================================

void testDualTierBridgeAndMultiRateScheduler() {
	using namespace engine::ai::htn;
	using namespace orra::ai;
	using namespace orra::ai::OrraEncounter;

	static_assert( HasTrait<LocomotionComponent, LocomotionTrait> );
	static_assert( HasTrait<CombatActuatorComponent, CombatTrait> );
	static_assert( HasTrait<AudioEmitterComponent, AudioTrait> );
	static_assert( !HasTrait<LocomotionComponent, CombatTrait> );

	Registry reg;
	registerEncounterComponents( reg );

	// Unhandled entity check (O(1) bitmask rejection)
	const Entity bareEntity = reg.create();
	{
		ActuationServices svc{};
		const Context<ActuationServices> ctx{ reg, svc };
		auto unhandled = bareEntity.dispatch( MoveCommandMsg{} ).run( ctx );
		assert( !unhandled && unhandled.error().index() == 0 &&
				std::get<0>( unhandled.error() ) == Delivery::Unhandled );
	}

	// Build 4-agent Saint Orra encounter pack + HerdCoordinator entity
	WorldState world{};
	assertAlertLevel( world, 1u, uint32_t( Symbol::AlertCombat ) );
	for ( uint32_t a = 1u; a <= 4u; ++a )
		assertSquadMember( world, 1u, a );
	assertWeaponReady( world, 1u, uint32_t( Symbol::WeaponDrawn ) );
	assertWeaponReady( world, 1u, uint32_t( Symbol::WeaponParryReady ) );
	assertThreatNear( world, 1u, 900u, uint32_t( Symbol::BandClose ) );
	assertThreatNear( world, 2u, 900u, uint32_t( Symbol::BandMid ) );
	assertThreatNear( world, 3u, 900u, uint32_t( Symbol::BandMid ) );
	assertFlankSlot( world, 1u, 2u, 102u, uint32_t( Symbol::SlotFree ) );
	assertSlotCoverLink( world, 2u, 12u );
	assertCoverNode( world, 12u, 102u, uint32_t( Symbol::CoverOpen ) );
	assertZoneClear( world, 102u );
	assertFlankSlot( world, 1u, 4u, 104u, uint32_t( Symbol::SlotFree ) );
	assertSlotCoverLink( world, 4u, 14u );
	assertCoverNode( world, 14u, 104u, uint32_t( Symbol::CoverOpen ) );
	assertZoneClear( world, 104u );

	const Entity herdEnt = reg.create();
	HerdCoordinatorComponent herdInit{};
	herdInit.squadId = 1u;
	herdInit.targetId = 900u;
	assert( reg.attach( herdEnt, herdInit ) );

	std::array<Entity, 4> agents{};
	for ( uint32_t i = 0u; i < 4u; ++i ) {
		agents[i] = reg.create();
		AgentAIComponent ai{};
		ai.agentId = i + 1u;
		ai.squadId = 1u;
		ai.stamina = 80u;
		assert( reg.attach( agents[i], ai ) );
		assert( reg.attach( agents[i], LocomotionComponent{ 460.0f } ) );
		assert( reg.attach( agents[i], CombatActuatorComponent{ 1.15f } ) );
		assert( reg.attach( agents[i], AudioEmitterComponent{ 1.0f } ) );
		assert( reg.hasTrait<LocomotionTrait>( agents[i] ) );
		assert( reg.hasTrait<CombatTrait>( agents[i] ) );
		assert( reg.hasTrait<AudioTrait>( agents[i] ) );
	}

	// Seed initial Tier-1 + Tier-2 plans and verify exact NodeGraph parity via Entity::dispatch()
	assert( reg.edit<HerdCoordinatorComponent>( herdEnt, [&]( HerdCoordinatorComponent& h ) {
		assert( h.planHerd( world ) );
		assert( h.applyRoleAssignments( world ) == 4u );
	} ) );
	for ( Entity e : agents ) {
		assert(
			reg.edit<AgentAIComponent>( e, [&]( AgentAIComponent& ai ) { assert( ai.planAgent( world ) ); } ) );
	}
	{
		// Verify Agent 1 (Vanguard) strike impulse matches CombatCover::evaluate() directly!
		const auto* ai0 = reg.get<AgentAIComponent>( agents[0] );
		assert( ai0 != nullptr && ai0->activePlan.size == 2u );
		ActuationServices svc{};
		const auto rep = executePlanOnEntity( reg, agents[0], *ai0, ai0->activePlan, svc );
		assert( rep.telegraphsDispatched == 1u && rep.impulsesDispatched == 1u && rep.unhandled == 0u &&
				rep.failed == 0u );
		const auto expectedCov = orra::graph::CombatCover::evaluate(
			{ ai0->armor, ai0->armorWear, ai0->weaponDisabled, ai0->braceHeld, svc.blockScale, svc.resistAt } );
		const float expectedImpulse =
			( 25.0f + float( ai0->activePlan.steps[1].args[2] ) * 0.5f ) * 1.15f * expectedCov.scale;
		assert( nearF( rep.totalAppliedImpulse, expectedImpulse, 1e-4f ) );
	}

	// Multi-Rate Event-Driven SystemScheduler test:
	// - AiHtnPlanning at 20 Hz (first periodic tick at 50 ms)
	// - InputCombat at 120 Hz emitting HtnAlertEvent @ 16.67 ms, CombatImpactEvent @ 25 ms,
	//   MemberDetachedEvent @ 33.33 ms -> immediate sub-frame wakeups BEFORE 50 ms!
	events::EventBus bus;
	tick::SystemScheduler scheduler( bus, false );
	AiEncounterController controller( reg, world, herdEnt );
	for ( Entity e : agents )
		assert( controller.addPackMember( e ) );
	controller.attachToScheduler( scheduler, bus );

	auto inputCfg = tick::SystemScheduler::preset( tick::Domain::InputControl );
	scheduler.registerEffectDomain(
		tick::Domain::InputControl, inputCfg,
		fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>(
			[&]( const tick::TickEnv& env ) -> fx::Result<tick::TickOutcome, tick::TickError> {
				const auto& clock = env.get<tick::TickClockView>();
				const auto& evRt = env.get<events::EventRuntime>();
				if ( clock.domainTick == 1u ) {
					// ~16.67 ms: Zone 102 compromised!
					events::HtnAlertEvent alert{};
					alert.alertKind = 102u;
					alert.groupId = 1u;
					alert.threatLevel = 0.9f;
					auto r = events::emit( alert, herdEnt ).run( evRt );
					assert( static_cast<bool>( r ) );
				} else if ( clock.domainTick == 2u ) {
					// 25.0 ms: Combat impact hits Vanguard (Agent 1)!
					events::CombatImpactEvent impact{};
					impact.impulseNs = 42.0f;
					impact.energyJ = 21.0f;
					auto r = events::emit( impact, agents[0] ).run( evRt );
					assert( static_cast<bool>( r ) );
				} else if ( clock.domainTick == 3u ) {
					// ~33.33 ms: Member detached on Agent 3!
					events::MemberDetachedEvent det{};
					det.parentEntity = agents[2];
					det.massKg = 1.8f;
					auto r = events::emit( det, agents[2] ).run( evRt );
					assert( static_cast<bool>( r ) );
				}
				return fx::Result<tick::TickOutcome, tick::TickError>::success(
					tick::TickOutcome::keepRunning() );
			} ) );

	// Step in 8 ms frames up to 40 ms (STRICTLY BEFORE the 50 ms 20 Hz periodic AI tick!)
	for ( int frame = 0; frame < 5; ++frame ) {
		const auto sEarly = scheduler.advanceBy( 8'000'000ull );
		assert( sEarly.effectErrors == 0u );
	}
	const auto& mEarly = controller.metrics();
	assert( mEarly.periodicTicks == 0u );
	assert( mEarly.eventWakeups == 3u );
	assert( mEarly.alertsProcessed == 1u );
	assert( mEarly.impactsProcessed == 1u );
	assert( mEarly.detachmentsProcessed == 1u );
	assert( mEarly.herdRepairs >= 1u );
	assert( mEarly.agentRepairs >= 2u );
	assert( mEarly.actionsDispatched > 0u );
	assert( mEarly.lastEventWakeNs < 40'000'000ull );

	// Confirm Agent 1 (Vanguard) switched to ParryHoldClose (EnterParryGuard) after CombatImpactEvent!
	const auto* vanguardAi = reg.get<AgentAIComponent>( agents[0] );
	assert( vanguardAi != nullptr && vanguardAi->activePlan.size == 2u );
	assert( vanguardAi->activePlan.steps[0].action == Action::EnterParryGuard );

	// Confirm Agent 2 (Flanker) surgically moved from compromised Zone 102 to Slot 4 / Cover 14!
	const auto* flankerAi = reg.get<AgentAIComponent>( agents[1] );
	assert( flankerAi != nullptr && flankerAi->activePlan.size == 4u );
	assert( flankerAi->activePlan.steps[0].action == Action::MoveToCover &&
			flankerAi->activePlan.steps[0].args[1] == 14u );
	assert( flankerAi->activePlan.steps[1].action == Action::MoveToSlot &&
			flankerAi->activePlan.steps[1].args[1] == 4u );

	// Step another 9 frames (72 ms -> t = 112 ms) -> 20 Hz baseline ticks run cleanly at 50 ms and 100 ms!
	for ( int frame = 0; frame < 9; ++frame ) {
		const auto sLate = scheduler.advanceBy( 8'000'000ull );
		assert( sLate.effectErrors == 0u );
	}
	assert( controller.metrics().periodicTicks == 2u );

	std::printf(
		"[PASS] Dual-Tier Herd->Individual HTN -> NodeGraphs -> Entity::dispatch + 20 Hz/Event Scheduler\n" );
}

// ============================================================================
// 8. Regression: Multi-Event Single-Tick Invalidation + >8 Zone Overflow Replan
// ============================================================================

void testMultiEventSingleTickInvalidation() {
	using namespace engine::ai::htn;
	using namespace orra::ai;
	using namespace orra::ai::OrraEncounter;

	Registry reg;
	registerEncounterComponents( reg );

	WorldState world{};
	assertAlertLevel( world, 1u, uint32_t( Symbol::AlertCombat ) );
	for ( uint32_t a = 1u; a <= 4u; ++a )
		assertSquadMember( world, 1u, a );
	assertWeaponReady( world, 1u, uint32_t( Symbol::WeaponDrawn ) );
	assertWeaponReady( world, 1u, uint32_t( Symbol::WeaponParryReady ) );
	assertThreatNear( world, 1u, 900u, uint32_t( Symbol::BandClose ) );
	assertThreatNear( world, 2u, 900u, uint32_t( Symbol::BandMid ) );
	assertThreatNear( world, 3u, 900u, uint32_t( Symbol::BandMid ) );
	assertFlankSlot( world, 1u, 2u, 102u, uint32_t( Symbol::SlotFree ) );
	assertSlotCoverLink( world, 2u, 12u );
	assertCoverNode( world, 12u, 102u, uint32_t( Symbol::CoverOpen ) );
	assertZoneClear( world, 102u );
	assertFlankSlot( world, 1u, 4u, 104u, uint32_t( Symbol::SlotFree ) );
	assertSlotCoverLink( world, 4u, 14u );
	assertCoverNode( world, 14u, 104u, uint32_t( Symbol::CoverOpen ) );
	assertZoneClear( world, 104u );

	const Entity herdEnt = reg.create();
	HerdCoordinatorComponent herdInit{};
	herdInit.squadId = 1u;
	herdInit.targetId = 900u;
	assert( reg.attach( herdEnt, herdInit ) );

	std::array<Entity, 4> agents{};
	for ( uint32_t i = 0u; i < 4u; ++i ) {
		agents[i] = reg.create();
		AgentAIComponent ai{};
		ai.agentId = i + 1u;
		ai.squadId = 1u;
		ai.stamina = 80u;
		assert( reg.attach( agents[i], ai ) );
		assert( reg.attach( agents[i], LocomotionComponent{ 460.0f } ) );
		assert( reg.attach( agents[i], CombatActuatorComponent{ 1.15f } ) );
		assert( reg.attach( agents[i], AudioEmitterComponent{ 1.0f } ) );
	}

	// Seed baseline plans: Agent 1 = PressCloseAttack, Agent 2 = FlankViaCoverAndStrike in Zone 102.
	assert( reg.edit<HerdCoordinatorComponent>( herdEnt, [&]( HerdCoordinatorComponent& h ) {
		assert( h.planHerd( world ) );
		assert( h.applyRoleAssignments( world ) == 4u );
	} ) );
	for ( Entity e : agents ) {
		assert(
			reg.edit<AgentAIComponent>( e, [&]( AgentAIComponent& ai ) { assert( ai.planAgent( world ) ); } ) );
	}
	assert( reg.get<AgentAIComponent>( agents[0] )->activePlan.steps[0].action == Action::TelegraphStrike );
	assert( reg.get<AgentAIComponent>( agents[1] )->activePlan.size == 4u );
	assert( reg.get<AgentAIComponent>( agents[1] )->activePlan.steps[0].args[1] == 12u );

	events::EventBus bus;
	tick::SystemScheduler scheduler( bus, false );
	AiEncounterController controller( reg, world, herdEnt );
	for ( Entity e : agents )
		assert( controller.addPackMember( e ) );
	controller.attachToScheduler( scheduler, bus );

	// Stage 1 (domainTick == 1): emit THREE distinct invalidations in ONE single tick:
	//   - HtnAlertEvent compromising Zone 102
	//   - CombatImpactEvent hitting Agent 1 (Vanguard)
	//   - MemberDetachedEvent detaching Agent 2 (Flanker -> stamina=10)
	// Stage 2 (domainTick == 3): emit 9 distinct zone alerts in ONE tick -> exercises >8 zone overflow replan!
	bool emitOverflow = false;
	auto inputCfg = tick::SystemScheduler::preset( tick::Domain::InputControl );
	scheduler.registerEffectDomain(
		tick::Domain::InputControl, inputCfg,
		fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>(
			[&]( const tick::TickEnv& env ) -> fx::Result<tick::TickOutcome, tick::TickError> {
				const auto& clock = env.get<tick::TickClockView>();
				const auto& evRt = env.get<events::EventRuntime>();
				if ( clock.domainTick == 1u ) {
					events::HtnAlertEvent alert{};
					alert.alertKind = 102u;
					alert.groupId = 1u;
					alert.threatLevel = 0.9f;
					assert( static_cast<bool>( events::emit( alert, herdEnt ).run( evRt ) ) );

					events::CombatImpactEvent impact{};
					impact.impulseNs = 45.0f;
					impact.energyJ = 22.5f;
					assert( static_cast<bool>( events::emit( impact, agents[0] ).run( evRt ) ) );

					events::MemberDetachedEvent det{};
					det.parentEntity = agents[1];
					det.massKg = 2.0f;
					assert( static_cast<bool>( events::emit( det, agents[1] ).run( evRt ) ) );
				} else if ( emitOverflow ) {
					emitOverflow = false;
					for ( uint16_t z = 201u; z <= 209u; ++z ) {
						events::HtnAlertEvent alert{};
						alert.alertKind = z;
						alert.groupId = 1u;
						alert.threatLevel = 0.8f;
						assert( static_cast<bool>( events::emit( alert, herdEnt ).run( evRt ) ) );
					}
				}
				return fx::Result<tick::TickOutcome, tick::TickError>::success(
					tick::TickOutcome::keepRunning() );
			} ) );

	// Step 24 ms (3 x 8 ms) so InputCombat domainTick == 1 (~16.67 ms) fires and wakes AI once BEFORE 50 ms!
	for ( int frame = 0; frame < 3; ++frame ) {
		const auto stepRes = scheduler.advanceBy( 8'000'000ull );
		assert( stepRes.effectErrors == 0u );
	}
	const auto& m1 = controller.metrics();
	assert( m1.periodicTicks == 0u );
	assert( m1.eventWakeups == 1u );
	assert( m1.alertsProcessed == 1u );
	assert( m1.impactsProcessed == 1u );
	assert( m1.detachmentsProcessed == 1u );

	// 1. Herd repaired Zone 102 -> Slot 4 (Zone 104) without dropping the alert!
	const auto* herd = reg.get<HerdCoordinatorComponent>( herdEnt );
	assert( herd != nullptr && herd->surgicalRepairs >= 1u );
	assert( herd->herdPlan.steps[2].action == Action::ReserveFlankSlot &&
			herd->herdPlan.steps[2].args[1] == 4u );

	// 2. Agent 1 (Vanguard) was NOT dropped by Agent 2's detach or Zone 102 alert -> ParryHoldClose!
	const auto* vanguard = reg.get<AgentAIComponent>( agents[0] );
	assert( vanguard != nullptr && vanguard->activePlan.size == 2u );
	assert( vanguard->activePlan.steps[0].action == Action::EnterParryGuard );

	// 3. Agent 2 (Flanker) exhausted (stamina=10) + Zone 102 retracted -> FallbackCoverReposition in Zone 104!
	const auto* flanker = reg.get<AgentAIComponent>( agents[1] );
	assert( flanker != nullptr && flanker->stamina == 10u );
	assert( flanker->activePlan.size == 2u );
	assert( flanker->activePlan.steps[0].action == Action::MoveToCover &&
			flanker->activePlan.steps[0].args[1] == 14u );
	assert( flanker->activePlan.steps[1].action == Action::ScanSector &&
			flanker->activePlan.steps[1].args[1] == 104u );

	// Stage 2: 9 distinct zones invalidated in ONE tick -> falls back cleanly to full replan!
	for ( uint32_t z = 201u; z <= 210u; ++z )
		assertZoneClear( world, z );
	const uint32_t herdFullBefore = herd->fullPlans;
	const uint32_t agent0FullBefore = vanguard->fullPlans;
	emitOverflow = true;
	for ( int frame = 0; frame < 2; ++frame ) {
		const auto stepRes = scheduler.advanceBy( 8'000'000ull );
		assert( stepRes.effectErrors == 0u );
	}
	assert( controller.metrics().alertsProcessed == 10u );
	assert( reg.get<HerdCoordinatorComponent>( herdEnt )->fullPlans == herdFullBefore + 1u );
	assert( reg.get<AgentAIComponent>( agents[0] )->fullPlans == agent0FullBefore + 1u );
	for ( uint32_t z = 201u; z <= 209u; ++z )
		assert( !world.containsExact<1u>( uint16_t( Relation::ZoneClear ), z ) );
	assert( world.containsExact<1u>( uint16_t( Relation::ZoneClear ), 210u ) );

	std::printf( "[PASS] Multi-Event Single-Tick Invalidation + >8 Zone Overflow Full-Replan Fallback\n" );
}

// ============================================================================
// 9. Hardware-Roofline Throughput Microbenchmarks (Zero-Alloc Hot Loops)
// ============================================================================

void benchNodeGraphAndHtn() {
	using Clock = std::chrono::steady_clock;
	auto elapsedNs = []( Clock::time_point t0, Clock::time_point t1 ) -> double {
		return double( std::chrono::duration_cast<std::chrono::nanoseconds>( t1 - t0 ).count() );
	};

	volatile float floatSink = 0.0f;
	volatile uint64_t u64Sink = 0u;
	constexpr size_t kBatchN = 4096u;
	constexpr int kBatchReps = 200;

	std::printf( "\n--- Hardware-Roofline Throughput Microbenchmarks ---\n" );

	// 9a. FibreProfile: evaluateBatch (AoS) vs evaluateBatchSoA (8-wide NEON)
	{
		using namespace orra::graph;
		std::vector<FibreProfile::Inputs> aosIn( kBatchN );
		std::vector<FibreProfile::Outputs> aosOut( kBatchN );
		std::vector<float> ppm( kBatchN ), coord( kBatchN ), loose( kBatchN ), oSig( kBatchN ), oMom( kBatchN ),
			oF0( kBatchN );
		for ( size_t i = 0; i < kBatchN; ++i ) {
			const float u = float( i & 255u ) / 255.0f;
			ppm[i] = 0.25f + 4.5f * u;
			coord[i] = -0.95f + 1.9f * u;
			loose[i] = 0.05f + 0.9f * float( ( i * 7u ) & 255u ) / 255.0f;
			aosIn[i] = FibreProfile::Inputs{ ppm[i], coord[i], loose[i] };
		}
		FibreProfile::InputsSoA inSoa{ ppm.data(), coord.data(), loose.data() };
		FibreProfile::OutputsSoA outSoa{ oSig.data(), oMom.data(), oF0.data() };

		FibreProfile::evaluateBatch( aosIn.data(), aosOut.data(), kBatchN );
		FibreProfile::evaluateBatchSoA( inSoa, outSoa, kBatchN );

		gAllocCalls = 0u;
		const auto t0 = Clock::now();
		for ( int r = 0; r < kBatchReps; ++r ) {
			FibreProfile::evaluateBatch( aosIn.data(), aosOut.data(), kBatchN );
			floatSink = floatSink + aosOut[size_t( r ) & ( kBatchN - 1u )].sigma;
		}
		const auto t1 = Clock::now();
		for ( int r = 0; r < kBatchReps; ++r ) {
			FibreProfile::evaluateBatchSoA( inSoa, outSoa, kBatchN );
			floatSink = floatSink + oSig[size_t( r ) & ( kBatchN - 1u )];
		}
		const auto t2 = Clock::now();
		assert( gAllocCalls == 0u );

		const double totalEnt = double( kBatchN ) * double( kBatchReps );
		std::printf( "[BENCH] FibreProfile   AoS: %6.3f ns/entity | SoA: %6.3f ns/entity\n",
					 elapsedNs( t0, t1 ) / totalEnt, elapsedNs( t1, t2 ) / totalEnt );
	}

	// 9b. Canopy (inline NEON exp): evaluateBatch (AoS) vs evaluateBatchSoA (8-wide NEON)
	{
		using namespace orra::graph;
		std::vector<Canopy::Inputs> aosIn( kBatchN );
		std::vector<Canopy::Outputs> aosOut( kBatchN );
		std::vector<float> perp( kBatchN ), maxB( kBatchN ), invG( kBatchN ), still( kBatchN ), outA( kBatchN );
		for ( size_t i = 0; i < kBatchN; ++i ) {
			perp[i] = 0.25f + 12.0f * ( float( i & 255u ) / 255.0f );
			maxB[i] = 0.85f;
			invG[i] = 0.35f;
			still[i] = 0.15f;
			aosIn[i] = Canopy::Inputs{ perp[i], maxB[i], invG[i], still[i] };
		}
		Canopy::InputsSoA inSoa{ perp.data(), maxB.data(), invG.data(), still.data() };
		Canopy::OutputsSoA outSoa{ outA.data() };

		Canopy::evaluateBatch( aosIn.data(), aosOut.data(), kBatchN );
		Canopy::evaluateBatchSoA( inSoa, outSoa, kBatchN );

		gAllocCalls = 0u;
		const auto t0 = Clock::now();
		for ( int r = 0; r < kBatchReps; ++r ) {
			Canopy::evaluateBatch( aosIn.data(), aosOut.data(), kBatchN );
			floatSink = floatSink + aosOut[size_t( r ) & ( kBatchN - 1u )].angleRadians;
		}
		const auto t1 = Clock::now();
		for ( int r = 0; r < kBatchReps; ++r ) {
			Canopy::evaluateBatchSoA( inSoa, outSoa, kBatchN );
			floatSink = floatSink + outA[size_t( r ) & ( kBatchN - 1u )];
		}
		const auto t2 = Clock::now();
		assert( gAllocCalls == 0u );

		const double totalEnt = double( kBatchN ) * double( kBatchReps );
		std::printf( "[BENCH] Canopy (exp)   AoS: %6.3f ns/entity | SoA: %6.3f ns/entity\n",
					 elapsedNs( t0, t1 ) / totalEnt, elapsedNs( t1, t2 ) / totalEnt );
	}

	// 9c. DirectSky (float3 + smoothstep): evaluateBatch (AoS) vs evaluateBatchSoA (8-wide NEON)
	{
		using namespace orra::graph;
		std::vector<DirectSky::Inputs> aosIn( kBatchN );
		std::vector<DirectSky::Outputs> aosOut( kBatchN );
		std::vector<float> day( kBatchN ), elev( kBatchN ), prec( kBatchN ), mist( kBatchN ), lx( kBatchN ),
			ly( kBatchN ), lz( kBatchN ), lsx( kBatchN ), lsy( kBatchN ), lsz( kBatchN ), hsx( kBatchN ),
			hsy( kBatchN ), hsz( kBatchN ), closs( kBatchN ), wcov( kBatchN ), hcov( kBatchN ),
			dcomp( kBatchN ), zcomp( kBatchN ), dx( kBatchN ), dy( kBatchN ), dz( kBatchN ), cld( kBatchN ),
			expO( kBatchN );
		for ( size_t i = 0; i < kBatchN; ++i ) {
			const float u = float( i & 255u ) / 255.0f;
			day[i] = 0.2f + 0.7f * u;
			elev[i] = 0.15f + 0.6f * u;
			prec[i] = 0.1f * u;
			mist[i] = 0.2f * ( 1.0f - u );
			lx[i] = 0.08f;
			ly[i] = 0.12f;
			lz[i] = 0.22f;
			lsx[i] = 0.95f;
			lsy[i] = 0.55f;
			lsz[i] = 0.25f;
			hsx[i] = 1.0f;
			hsy[i] = 0.97f;
			hsz[i] = 0.92f;
			closs[i] = 0.65f;
			wcov[i] = 0.55f;
			hcov[i] = 0.40f;
			dcomp[i] = 0.35f;
			zcomp[i] = 0.20f;
			aosIn[i] = DirectSky::Inputs{ day[i],
										  elev[i],
										  prec[i],
										  mist[i],
										  simd_float3{ lx[i], ly[i], lz[i] },
										  simd_float3{ lsx[i], lsy[i], lsz[i] },
										  simd_float3{ hsx[i], hsy[i], hsz[i] },
										  closs[i],
										  wcov[i],
										  hcov[i],
										  dcomp[i],
										  zcomp[i] };
		}
		DirectSky::InputsSoA inSoa{ day.data(),	 elev.data(),  prec.data(), mist.data(),  lx.data(),
									ly.data(),	 lz.data(),	   lsx.data(),	lsy.data(),	  lsz.data(),
									hsx.data(),	 hsy.data(),   hsz.data(),	closs.data(), wcov.data(),
									hcov.data(), dcomp.data(), zcomp.data() };
		DirectSky::OutputsSoA outSoa{ dx.data(), dy.data(), dz.data(), cld.data(), expO.data() };

		DirectSky::evaluateBatch( aosIn.data(), aosOut.data(), kBatchN );
		DirectSky::evaluateBatchSoA( inSoa, outSoa, kBatchN );

		gAllocCalls = 0u;
		const auto t0 = Clock::now();
		for ( int r = 0; r < kBatchReps; ++r ) {
			DirectSky::evaluateBatch( aosIn.data(), aosOut.data(), kBatchN );
			floatSink = floatSink + aosOut[size_t( r ) & ( kBatchN - 1u )].exposure;
		}
		const auto t1 = Clock::now();
		for ( int r = 0; r < kBatchReps; ++r ) {
			DirectSky::evaluateBatchSoA( inSoa, outSoa, kBatchN );
			floatSink = floatSink + expO[size_t( r ) & ( kBatchN - 1u )];
		}
		const auto t2 = Clock::now();
		assert( gAllocCalls == 0u );

		const double totalEnt = double( kBatchN ) * double( kBatchReps );
		std::printf( "[BENCH] DirectSky      AoS: %6.3f ns/entity | SoA: %6.3f ns/entity\n",
					 elapsedNs( t0, t1 ) / totalEnt, elapsedNs( t1, t2 ) / totalEnt );
	}

	// 9d. Spring<float>::advance (fixed-rate matrix-exponential coeff cache)
	{
		using namespace engine::graph;
		constexpr int kSpringReps = 200000;
		constexpr float dt = 1.0f / 60.0f;
		Spring<float> s( 12.0f, 0.7f, 0.0f );
		s.setTarget( 1.0f );
		s.advance( dt ); // Warm coeff cache

		gAllocCalls = 0u;
		const auto t0 = Clock::now();
		for ( int i = 0; i < kSpringReps; ++i ) {
			if ( ( i & 63 ) == 0 )
				s.target = ( ( i & 64 ) != 0 ) ? 1.0f : -1.0f;
			s.advance( dt );
		}
		const auto t1 = Clock::now();
		assert( gAllocCalls == 0u );
		floatSink = floatSink + s.position;
		std::printf( "[BENCH] Spring<float>  advance (cached): %6.3f ns/advance\n",
					 elapsedNs( t0, t1 ) / double( kSpringReps ) );
	}

	// 9e. OrraEncounterHtn: planHerdPlan, planAgentPlan, repairMatchingBranches (NullTrace vs ByrdTrace)
	{
		using namespace engine::ai::htn;
		using namespace orra::ai::OrraEncounter;
		constexpr int kHtnReps = 20000;

		WorldState world{};
		assertAlertLevel( world, 1u, uint32_t( Symbol::AlertCombat ) );
		for ( uint32_t a = 1u; a <= 4u; ++a )
			assertSquadMember( world, 1u, a );
		assertWeaponReady( world, 1u, uint32_t( Symbol::WeaponDrawn ) );
		assertWeaponReady( world, 1u, uint32_t( Symbol::WeaponParryReady ) );
		assertHasRole( world, 1u, uint32_t( Symbol::Vanguard ) );
		assertHasRole( world, 2u, uint32_t( Symbol::Flanker ) );
		assertThreatNear( world, 1u, 900u, uint32_t( Symbol::BandClose ) );
		assertThreatNear( world, 2u, 900u, uint32_t( Symbol::BandMid ) );
		assertFlankSlot( world, 1u, 1u, 101u, uint32_t( Symbol::SlotFree ) );
		assertSlotCoverLink( world, 1u, 11u );
		assertCoverNode( world, 11u, 101u, uint32_t( Symbol::CoverOpen ) );
		assertFlankSlot( world, 1u, 2u, 102u, uint32_t( Symbol::SlotFree ) );
		assertSlotCoverLink( world, 2u, 12u );
		assertCoverNode( world, 12u, 102u, uint32_t( Symbol::CoverOpen ) );
		assertZoneClear( world, 102u );

		Plan herdPlan{};
		Plan agentPlan{};
		ByrdTrace trace{};
		const UtilityContext util{ 0.35f, 0.20f, 0.15f, 1.0f, uint32_t( Symbol::Vanguard ), 0u };
		bool anyFailed = false;

		assert( planHerdPlan( world, herdPlan, 1u, 900u ) );
		assert( planAgentPlan( world, agentPlan, 2u, 1u, 80u ) );

		gAllocCalls = 0u;
		const auto th0 = Clock::now();
		for ( int i = 0; i < kHtnReps; ++i ) {
			(void)planHerdPlan( world, herdPlan, 1u, 900u, nullptr );
			u64Sink = u64Sink + herdPlan.size;
		}
		const auto th1 = Clock::now();
		for ( int i = 0; i < kHtnReps; ++i ) {
			trace.clear();
			(void)planHerdPlan( world, herdPlan, 1u, 900u, &trace );
			u64Sink = u64Sink + herdPlan.size;
		}
		const auto th2 = Clock::now();

		const auto ta0 = Clock::now();
		for ( int i = 0; i < kHtnReps; ++i ) {
			(void)planAgentPlan( world, agentPlan, 1u, 1u, 80u, nullptr, &util );
			(void)planAgentPlan( world, agentPlan, 2u, 1u, 80u, nullptr );
			u64Sink = u64Sink + agentPlan.size;
		}
		const auto ta1 = Clock::now();
		for ( int i = 0; i < kHtnReps; ++i ) {
			trace.clear();
			(void)planAgentPlan( world, agentPlan, 1u, 1u, 80u, &trace, &util );
			trace.clear();
			(void)planAgentPlan( world, agentPlan, 2u, 1u, 80u, &trace );
			u64Sink = u64Sink + agentPlan.size;
		}
		const auto ta2 = Clock::now();

		// Surgical branch repair benchmark (Zone 102 Flanker branch in-place splice)
		assert( planHerdPlan( world, herdPlan, 1u, 900u, nullptr ) );
		const auto tr0 = Clock::now();
		for ( int i = 0; i < kHtnReps; ++i ) {
			const uint32_t rep = repairMatchingBranches( world, herdPlan, kAny, 102u, anyFailed, nullptr );
			u64Sink = u64Sink + rep;
		}
		const auto tr1 = Clock::now();
		for ( int i = 0; i < kHtnReps; ++i ) {
			trace.clear();
			const uint32_t rep = repairMatchingBranches( world, herdPlan, kAny, 102u, anyFailed, &trace );
			u64Sink = u64Sink + rep;
		}
		const auto tr2 = Clock::now();
		assert( gAllocCalls == 0u );

		std::printf( "[BENCH] HTN planHerd   NullTrace: %7.1f ns/plan   | ByrdTrace: %7.1f ns/plan\n",
					 elapsedNs( th0, th1 ) / double( kHtnReps ), elapsedNs( th1, th2 ) / double( kHtnReps ) );
		std::printf( "[BENCH] HTN planAgent  NullTrace: %7.1f ns/plan   | ByrdTrace: %7.1f ns/plan\n",
					 elapsedNs( ta0, ta1 ) / double( kHtnReps * 2 ),
					 elapsedNs( ta1, ta2 ) / double( kHtnReps * 2 ) );
		std::printf( "[BENCH] HTN repair     NullTrace: %7.1f ns/repair | ByrdTrace: %7.1f ns/repair\n",
					 elapsedNs( tr0, tr1 ) / double( kHtnReps ), elapsedNs( tr1, tr2 ) / double( kHtnReps ) );
	}
	(void)floatSink;
	(void)u64Sink;
}

} // namespace

int main() {
	testNodeGraphOptimizerBatchAndDual();
	testAnalyticalSprings();
	testHotReloadMacDylib();
	testWorldStateRelationalIndex();
	testHtnBacktrackingUtilityTraceZeroAlloc();
	testIncrementalSubtreePlanRepair();
	testDualTierBridgeAndMultiRateScheduler();
	testMultiEventSingleTickInvalidation();
	benchNodeGraphAndHtn();
	std::printf( "ALL WAVE 3 NODEGRAPH + HTN AI TESTS PASSED!\n" );
	return 0;
}
