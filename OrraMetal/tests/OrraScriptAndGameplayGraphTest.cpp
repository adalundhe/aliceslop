// Comprehensive Pure C++20 Verification Suite for OrraScript Compiler/VM &
// Gameplay Execution NodeGraph (Control Flow + ECS + Script Interop).
//
//   - Suite 0: Strict Mirrored JSON Config (Scripting/orra_script_compiler_config.json),
//              Programmatic Overrides & Negative Controls
//   - Suite 1: OrraScript Full Language Proofs (Functions, Recursion, Structs &
//              Value Semantics, Arrays, for/while/break/continue, if/else,
//              Short-Circuit &&/||, Vec3 & Math Intrinsics, Custom Host Fn,
//              Constant Folding + Dead-Jump Optimization, SandboxedScriptVm Lowering)
//   - Suite 2: Reflected ECS Registry Integration (Reflect<T> + engine::ecs::Registry)
//              for ecs_get / ecs_set & Event Emission
//   - Suite 3: Cooperative Coroutines (yield + wait_sec) & Tick-Rate Invariance
//              (60 Hz vs 120 Hz)
//   - Suite 4: State-Preserving Hot-Reload & Deterministic Instruction-Budget Sandbox
//   - Suite 5: Exact file:line:col Structured Diagnostics (8+ Distinct Error Classes)
//   - Suite 6: Zero Steady-State Heap Allocations Across 10,000 OrraScript VM Calls
//   - Suite 7: Gameplay Execution NodeGraph (raycast_query -> branch -> do_once ->
//              delay -> apply_impulse + emit_event + call_script + set_component +
//              play_anim_trigger, branch side-effect gating, gate/counter/for_loop,
//              C++20 Codegen Audit, Injection Guard, 60 Hz vs 120 Hz delay invariance,
//              & Zero Steady-State Heap Allocations Across 10,000 Graph Ticks)
//   - Suite 8: Unified SandboxedScriptVm Gameplay Lowering & Binary Serialization
//              (Full OrraScript + Gameplay NodeGraph both executing directly on VmProgram)
//   - Suite 9: Explicit Failure on Missing ECS Reads (MissingEntity / MissingComponent
//              with file:line:col / node diagnostics, NEVER silent 0) + has_component(...)
//   - Suite 10: Atomic Hot-Reload & Initializer Rollback (compile error & init fault)
//   - Suite 11: Multi-Rate Residual-dt Sync (30/60/120/144/240 Hz coroutines & delays)
//               + Event- & Effect-Driven SystemScheduler / EventBus Zero-Polling Proof

#include "Engine/Graph/GraphInterpreter.hpp"
#include "Engine/Scripting/OrraScriptCompiler.hpp"

#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <new>
#include <sstream>
#include <stdexcept>
#include <stdlib.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// ============================================================================
// Global Allocation Counter for Strict Zero-Steady-State-Allocation Proofs
// ============================================================================

namespace {

std::atomic<bool> gTrackHeapAllocs{ false };
std::atomic<uint64_t> gHeapAllocCount{ 0ull };

void recordAllocIfTracking() noexcept {
	if ( gTrackHeapAllocs.load( std::memory_order_relaxed ) ) {
		gHeapAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	}
}

struct ScopedZeroAllocGuard {
	ScopedZeroAllocGuard() noexcept {
		gHeapAllocCount.store( 0ull, std::memory_order_relaxed );
		gTrackHeapAllocs.store( true, std::memory_order_seq_cst );
	}

	~ScopedZeroAllocGuard() noexcept { gTrackHeapAllocs.store( false, std::memory_order_seq_cst ); }

	[[nodiscard]] uint64_t finishAndReadCount() noexcept {
		gTrackHeapAllocs.store( false, std::memory_order_seq_cst );
		return gHeapAllocCount.load( std::memory_order_relaxed );
	}
};

} // namespace

void* operator new( std::size_t sz ) {
	recordAllocIfTracking();
	const std::size_t req = ( sz == 0u ) ? 1u : sz;
	void* p = std::malloc( req );
	if ( !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void* operator new[]( std::size_t sz ) { return ::operator new( sz ); }

void* operator new( std::size_t sz, std::align_val_t al ) {
	recordAllocIfTracking();
	std::size_t align = static_cast<std::size_t>( al );
	if ( align < sizeof( void* ) ) {
		align = sizeof( void* );
	}
	const std::size_t req = ( sz == 0u ) ? align : ( ( sz + align - 1u ) & ~( align - 1u ) );
	void* p = nullptr;
	if ( ::posix_memalign( &p, align, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void* operator new[]( std::size_t sz, std::align_val_t al ) { return ::operator new( sz, al ); }

void operator delete( void* p ) noexcept { std::free( p ); }
void operator delete[]( void* p ) noexcept { std::free( p ); }
void operator delete( void* p, std::size_t ) noexcept { std::free( p ); }
void operator delete[]( void* p, std::size_t ) noexcept { std::free( p ); }
void operator delete( void* p, std::align_val_t ) noexcept { std::free( p ); }
void operator delete[]( void* p, std::align_val_t ) noexcept { std::free( p ); }
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept { std::free( p ); }
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept { std::free( p ); }

// ============================================================================
// Reflected ECS Test Components (Engine-Generic)
// ============================================================================

namespace test_ecs {

struct HealthComponent {
	float hp = 100.0f;
	float maxHp = 100.0f;
};

struct MotionComponent {
	float vx = 0.0f;
	float vy = 0.0f;
	float vz = 0.0f;
};

} // namespace test_ecs

template <> struct engine::core::extensibility::Reflect<test_ecs::HealthComponent> {
	static constexpr std::string_view typeName = "Health";
	static constexpr auto fields() noexcept {
		return std::make_tuple(
			field<&test_ecs::HealthComponent::hp>( "hp" ),
			field<&test_ecs::HealthComponent::maxHp>( "maxHp" ) );
	}
};

template <> struct engine::core::extensibility::Reflect<test_ecs::MotionComponent> {
	static constexpr std::string_view typeName = "Motion";
	static constexpr auto fields() noexcept {
		return std::make_tuple(
			field<&test_ecs::MotionComponent::vx>( "vx" ),
			field<&test_ecs::MotionComponent::vy>( "vy" ),
			field<&test_ecs::MotionComponent::vz>( "vz" ) );
	}
};

// ============================================================================
// Test Helpers
// ============================================================================

namespace {

using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;
using namespace engine::scripting;
using namespace engine::graph;

void require( bool cond, const std::string& msg ) {
	if ( !cond ) {
		throw std::runtime_error( "OrraScriptAndGameplayGraphTest FAILED: " + msg );
	}
}

[[nodiscard]] bool nearD( double a, double b, double eps = 1e-4 ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::fabs( a - b ) <= eps;
}

[[nodiscard]] std::filesystem::path findOrraMetalRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::is_directory( cur / "Engine" / "Config", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	throw std::runtime_error( "Unable to locate OrraMetal root from current working directory" );
}

[[nodiscard]] std::string formatDiagnostics( const std::vector<engine::scripting::CompileDiagnostic>& diags ) {
	std::ostringstream oss;
	for ( const auto& d : diags ) {
		oss << d.format() << '\n';
	}
	return oss.str();
}

// ============================================================================
// Suite 0: Strict Mirrored JSON Config & Negative Controls
// ============================================================================

void runSuite0ConfigMirror() {
	const std::filesystem::path orraRoot = findOrraMetalRoot();
	ConfigRegistry registry( orraRoot );

	auto loaded = OrraScriptCompilerConfig::loadDefaultConfig( registry );
	require( bool( loaded ),
			 "load Scripting/OrraScriptCompiler config: " + ( loaded ? "" : loaded.error().format() ) );

	const OrraScriptCompilerConfig& cfg = *loaded.value();
	require( cfg.schemaVersion == 1u, "schema_version == 1" );
	require( cfg.enabled, "enabled == true" );
	require( cfg.maxInstructionsPerCall == 100000ull, "max_instructions_per_call == 100000" );
	require( cfg.maxCallDepth == 128u, "max_call_depth == 128" );
	require( cfg.initialStackCapacity == 2048u, "initial_stack_capacity == 2048" );
	require( cfg.initialHeapSlots == 1024u, "initial_heap_slots == 1024" );
	require( cfg.maxAstDepth == 256u, "max_ast_depth == 256" );
	require( cfg.enableConstantFolding, "enable_constant_folding == true" );
	require( cfg.enableDeadJumpElimination, "enable_dead_jump_elimination == true" );
	require( cfg.trapOnNonFiniteFloat, "trap_on_non_finite_float == true" );
	require( cfg.preserveLiveStateOnHotReload, "preserve_live_state_on_hot_reload == true" );

	// Programmatic override + live reload
	registry.setEngineOverrideJson( "Scripting/OrraScriptCompiler",
									R"({"max_instructions_per_call": 5000, "enable_constant_folding": false})" );
	auto rel = registry.reloadIfModified( "Engine/Scripting/OrraScriptCompiler" );
	require( bool( rel ) && rel.value() == engine::core::ReloadStatus::Reloaded, "reload override" );
	const auto& updated = registry.get<OrraScriptCompilerConfig>( "Engine/Scripting/OrraScriptCompiler" );
	require( updated.maxInstructionsPerCall == 5000ull && !updated.enableConstantFolding, "override applied" );

	// Negative Control 1: Unknown key rejected strictly
	{
		ConfigRegistry negReg( orraRoot );
		negReg.setEngineOverrideJson( "Scripting/OrraScriptCompiler", R"({"unexpected_knob": 42})" );
		auto bad = OrraScriptCompilerConfig::loadDefaultConfig( negReg );
		require( !bad && bad.error().code == ConfigErrorCode::UnknownKey, "reject unknown config key" );
	}
	// Negative Control 2: Wrong schema_version rejected
	{
		ConfigRegistry negReg( orraRoot );
		auto bad = negReg.loadFromMemory<OrraScriptCompilerConfig>( "bad_ver", R"({"schema_version": 2})" );
		require( !bad && bad.error().code == ConfigErrorCode::SchemaVersionMismatch, "reject wrong schema_version" );
	}
	// Negative Control 3: Out-of-range value rejected
	{
		ConfigRegistry negReg( orraRoot );
		negReg.setEngineOverrideJson( "Scripting/OrraScriptCompiler", R"({"max_call_depth": 0})" );
		auto bad = OrraScriptCompilerConfig::loadDefaultConfig( negReg );
		require( !bad && bad.error().code == ConfigErrorCode::RangeViolation, "reject out-of-range max_call_depth" );
	}
	// Negative Control 4: Disabled compiler & runtime
	{
		OrraScriptCompilerConfig disCfg = cfg;
		disCfg.enabled = false;
		OrraScriptCompiler comp( disCfg );
		auto cr = comp.compile( "fn f() -> int { return 1; }", "disabled.os" );
		require( !cr.ok && !cr.diagnostics.empty() && cr.diagnostics[0].code == DiagnosticCode::CompilerDisabled,
				 "disabled compiler returns CompilerDisabled" );
		OrraScriptRuntime rt( disCfg );
		auto rr = rt.call( "f" );
		require( rr.status == RuntimeStatus::Disabled, "disabled runtime returns Disabled" );
	}

	std::cout << "[PASS] Suite 0: Strict Config Mirror, Overrides & Negative Controls\n";
}

// ============================================================================
// Suite 1: Full OrraScript Language, Optimizer & SandboxedScriptVm Lowering
// ============================================================================

bool customScaleFn( void* userData, const ScriptValue* args, uint32_t argCount, ScriptValue& outResult ) noexcept {
	if ( argCount != 1u || !userData ) {
		return false;
	}
	const double factor = *static_cast<const double*>( userData );
	outResult = ScriptValue::makeFloat( args[0].asFloat() * factor );
	return true;
}

void runSuite1LanguageAndOptimizer() {
	OrraScriptCompilerConfig cfg{};
	OrraScriptCompiler compiler( cfg );

	double hostFactor = 2.5;
	compiler.registerHostFunction( CustomHostFunctionDecl{
		"host_scale",
		{ ScriptType::makeFloat() },
		ScriptType::makeFloat(),
		&customScaleFn,
		&hostFactor,
	} );

	static constexpr std::string_view kSource = R"OS(
// Line comment test
/* Multi-line block
   comment test */
const K_FOLDED = 2 + 3 * 4;
const K_SCALE: float = 1.5 + 0.5;

struct Vec3 {
    x: float,
    y: float,
    z: float
}

let mut g_short_circuit_hits: int = 0;

fn bump_true() -> bool {
    g_short_circuit_hits += 1;
    return true;
}

fn fib(n: int) -> int {
    if n <= 1 {
        return n;
    } else {
        return fib(n - 1) + fib(n - 2);
    }
}

fn factorial(n: int) -> int {
    if n <= 1 {
        return 1;
    }
    return n * factorial(n - 1);
}

fn test_control_and_arrays(limit: int) -> int {
    let mut arr = [10, 20, 30, 40, 50];
    let n = len(arr);
    let mut sum: int = 0;
    for i in 0..n {
        if i == 2 {
            continue;
        }
        if i >= limit {
            break;
        }
        arr[i] = arr[i] + i;
        sum += arr[i];
    }
    let mut w: int = 0;
    let mut wsum: int = 0;
    while w < 6 {
        w += 1;
        if w == 3 {
            continue;
        }
        if w == 5 {
            break;
        }
        wsum += w;
    }
    // arr modified at 0 (10), 1 (21), skipped 2, 3 (43) => sum = 74
    // wsum adds 1 + 2 + 4 = 7; K_FOLDED = 14 => 74 + 7 + 14 = 95
    return sum + wsum + K_FOLDED;
}

fn test_short_circuit() -> int {
    g_short_circuit_hits = 0;
    let a = false && bump_true();
    let b = true || bump_true();
    let c = !a && b && bump_true();
    if c {
        return g_short_circuit_hits;
    } else if a {
        return -1;
    } else {
        return -2;
    }
}

fn test_structs_and_vec3(dx: float) -> float {
    let v0 = Vec3 { x: 3.0, y: 4.0, z: 0.0 };
    let mut v1 = v0;
    v1.x += dx;
    // Value semantics: v0.x must remain 3.0 while v1.x == 3.0 + dx
    let d = dot3(v0, v1);
    let l0 = len3(v0);
    let l1 = len3(0.0, 3.0, 4.0);
    let m = clamp(lerp(0.0, 10.0, 0.25), 0.0, 5.0) + sqrt(16.0) + sin(0.0) + cos(0.0);
    let scaled = host_scale(K_SCALE);
    return d + l0 + l1 + m + scaled + (v0.x - 3.0);
}
)OS";

	auto compiled = compiler.compile( kSource, "language_proof.os" );
	require( compiled.ok, "compile language_proof.os: " + formatDiagnostics( compiled.diagnostics ) );

	// Verify optimizer folded constants and eliminated dead jumps/unreachable code
	require( compiled.module.optStats.constantsFolded > 0u,
			 "optimizer folded constants (expected > 0)" );
	require( compiled.module.optStats.deadJumpsEliminated > 0u,
			 "optimizer eliminated unreachable/dead jumps (expected > 0)" );
	require( compiled.module.optStats.instructionsAfterOpt < compiled.module.optStats.instructionsBeforeOpt,
			 "optimizer reduced bytecode instruction count" );

	OrraScriptRuntime rt( cfg );
	rt.registerHostFunctions( compiler.customHostFunctions() );
	rt.loadModule( compiled.module );

	// Recursion: fib(10) == 55, factorial(6) == 720
	{
		const std::array<ScriptValue, 1> args = { ScriptValue::makeInt( 10 ) };
		const auto res = rt.call( "fib", args );
		require( res.status == RuntimeStatus::Ok && res.returnValue.asInt() == 55, "fib(10) == 55" );
	}
	{
		const std::array<ScriptValue, 1> args = { ScriptValue::makeInt( 6 ) };
		const auto res = rt.call( "factorial", args );
		require( res.status == RuntimeStatus::Ok && res.returnValue.asInt() == 720, "factorial(6) == 720" );
	}

	// Arrays + for + while + break + continue + const folding
	{
		const std::array<ScriptValue, 1> args = { ScriptValue::makeInt( 4 ) };
		const auto res = rt.call( "test_control_and_arrays", args );
		require( res.status == RuntimeStatus::Ok && res.returnValue.asInt() == 95,
				 "test_control_and_arrays(4) == 95, got " + std::to_string( res.returnValue.asInt() ) );
	}

	// Short-circuit && and ||
	{
		const auto res = rt.call( "test_short_circuit" );
		require( res.status == RuntimeStatus::Ok && res.returnValue.asInt() == 1,
				 "short-circuit && and || invoked side-effect function exactly once" );
	}

	// Structs, value semantics, Vec3 math, builtins, custom host function
	// dx = 2.0 => v0=(3,4,0), v1=(5,4,0), d=31, l0=5, l1=5, m=2.5+4+0+1=7.5, scaled=2.0*2.5=5.0 => total=53.5
	{
		const std::array<ScriptValue, 1> args = { ScriptValue::makeFloat( 2.0 ) };
		const auto res = rt.call( "test_structs_and_vec3", args );
		require( res.status == RuntimeStatus::Ok && nearD( res.returnValue.asFloat(), 53.5, 1e-6 ),
				 "test_structs_and_vec3(2.0) == 53.5, got " + std::to_string( res.returnValue.asFloat() ) );
	}

	// Direct lowering to SandboxedScriptVm + binary round-trip + gas-metered execution
	{
		auto lowered = OrraScriptCompiler::lowerFunctionToSandboxedVm( compiled.module, "fib" );
		require( lowered.has_value(), "lower fib to SandboxedScriptVm VmProgram" );

		const auto bytes = engine::core::extensibility::serializeVmProgram( *lowered );
		auto decoded = engine::core::extensibility::deserializeVmProgram( bytes );
		require( bool( decoded ) && decoded.value() == *lowered, "VmProgram binary serialize/deserialize round-trip" );

		engine::core::extensibility::ScriptingVmConfig vmCfg{};
		vmCfg.defaultGasLimit = 200000ull;
		vmCfg.linearMemoryBytes = compiled.module.vmRequiredMemoryBytes;
		engine::core::extensibility::SandboxedScriptVm vm( vmCfg );

		const std::array<std::pair<uint8_t, uint64_t>, 1> initRegs = { { { 0u, 10ull } } };
		const auto vmRes = vm.execute( decoded.value(), std::nullopt, initRegs );
		require( vmRes.status == engine::core::extensibility::VmStatus::Halted && vmRes.regI64( 0u ) == 55,
				 "SandboxedScriptVm lowered fib(10) == 55" );

		// Gas limit enforcement
		const auto oomGas = vm.execute( decoded.value(), 20ull, initRegs );
		require( oomGas.status == engine::core::extensibility::VmStatus::OutOfGas,
				 "SandboxedScriptVm gas metering halts with OutOfGas" );
	}

	std::cout << "[PASS] Suite 1: OrraScript Language, Optimizer & SandboxedScriptVm Lowering\n";
}

// ============================================================================
// Suite 2: Reflected ECS Registry Integration & Event Emission
// ============================================================================

void runSuite2ReflectedEcsIntegration() {
	engine::ecs::Registry world;
	const engine::ecs::Entity hero = world.create();
	require( world.bind( 101u, hero ), "bind entity ID 101" );
	require( world.attach( hero, test_ecs::HealthComponent{ 100.0f, 100.0f } ), "attach Health" );
	require( world.attach( hero, test_ecs::MotionComponent{ 1.0f, 0.0f, 0.0f } ), "attach Motion" );

	ReflectedEcsBridge ecsBridge( world );
	ecsBridge.bindReflectedComponent<test_ecs::HealthComponent>();
	ecsBridge.bindReflectedComponent<test_ecs::MotionComponent>();
	const ScriptHostBridge host = ecsBridge.asHostBridge();

	static constexpr std::string_view kSource = R"OS(
fn apply_hit(ent: int, damage: float, knock_x: float) -> float {
    let cur_hp = ecs_get(ent, "Health", "hp");
    let max_hp = ecs_get(ent, "Health", "maxHp");
    let next_hp = clamp(cur_hp - damage, 0.0, max_hp);
    ecs_set(ent, "Health", "hp", next_hp);
    let vx = ecs_get(ent, "Motion", "vx");
    ecs_set(ent, "Motion", "vx", vx + knock_x);
    let dealt = cur_hp - next_hp;
    emit_event("on_damage", ent, dealt);
    return next_hp;
}
)OS";

	OrraScriptCompiler compiler;
	auto compiled = compiler.compile( kSource, "ecs_combat.os" );
	require( compiled.ok, "compile ecs_combat.os: " + formatDiagnostics( compiled.diagnostics ) );

	OrraScriptRuntime rt;
	rt.loadModule( compiled.module, &host );

	const std::array<ScriptValue, 3> args = {
		ScriptValue::makeInt( 101 ),
		ScriptValue::makeFloat( 35.0 ),
		ScriptValue::makeFloat( 4.5 ),
	};
	const auto res = rt.call( "apply_hit", args, &host );
	require( res.status == RuntimeStatus::Ok && nearD( res.returnValue.asFloat(), 65.0 ), "apply_hit returned 65.0" );

	const auto* hp = world.get<test_ecs::HealthComponent>( hero );
	const auto* mot = world.get<test_ecs::MotionComponent>( hero );
	require( hp != nullptr && nearD( hp->hp, 65.0 ), "ECS HealthComponent.hp updated to 65.0" );
	require( mot != nullptr && nearD( mot->vx, 5.5 ), "ECS MotionComponent.vx updated to 5.5" );
	require( ecsBridge.events().size() == 1u, "exactly 1 event emitted" );
	require( ecsBridge.events()[0].eventName == "on_damage" && ecsBridge.events()[0].entityId == 101 &&
				 nearD( ecsBridge.events()[0].payload, 35.0 ),
			 "emitted event payload matches" );

	std::cout << "[PASS] Suite 2: Reflected ECS Registry Integration & Event Emission\n";
}

// ============================================================================
// Suite 3: Cooperative Coroutines (yield / wait_sec) & Tick-Rate Invariance
// ============================================================================

void runSuite3Coroutines() {
	static constexpr std::string_view kSource = R"OS(
fn patrol_routine(ent: int) -> float {
    emit_event("stage_1", ent, 1.0);
    yield 10.0;
    wait_sec(0.5);
    emit_event("stage_2", ent, 2.0);
    yield 20.0;
    wait_sec(0.25);
    emit_event("stage_3", ent, 3.0);
    return 30.0;
}
)OS";

	OrraScriptCompiler compiler;
	auto compiled = compiler.compile( kSource, "coro.os" );
	require( compiled.ok, "compile coro.os: " + formatDiagnostics( compiled.diagnostics ) );

	auto runAtHz = [&]( double hz ) -> std::pair<double, double> {
		engine::ecs::Registry world;
		ReflectedEcsBridge ecsBridge( world );
		const ScriptHostBridge host = ecsBridge.asHostBridge();

		OrraScriptRuntime rt;
		rt.reserveCoroutines( 4u );
		rt.loadModule( compiled.module, &host );

		const double dt = 1.0 / hz;
		const std::array<ScriptValue, 1> args = { ScriptValue::makeInt( 7 ) };

		// Tick 0: runs up to `yield 10.0`
		auto r = rt.startCoroutine( "patrol_routine", args, &host );
		require( r.status == RuntimeStatus::SuspendedYield && nearD( r.returnValue.asFloat(), 10.0 ),
				 "coroutine yielded 10.0" );
		const uint32_t cid = r.coroutineId;
		require( rt.isCoroutineActive( cid ), "coroutine is active after first yield" );

		// Resume past first yield into wait_sec(0.5)
		r = rt.resumeCoroutine( cid, 0.0, &host );
		require( r.status == RuntimeStatus::SuspendedWait, "coroutine suspended in wait_sec(0.5)" );

		double wait1Elapsed = 0.0;
		for ( int t = 0; t < 200; ++t ) {
			wait1Elapsed += dt;
			r = rt.resumeCoroutine( cid, dt, &host );
			if ( r.status != RuntimeStatus::SuspendedWait ) {
				break;
			}
		}
		require( r.status == RuntimeStatus::SuspendedYield && nearD( r.returnValue.asFloat(), 20.0 ),
				 "coroutine resumed after 0.5s and yielded 20.0" );

		// Resume past second yield into wait_sec(0.25)
		r = rt.resumeCoroutine( cid, 0.0, &host );
		require( r.status == RuntimeStatus::SuspendedWait, "coroutine suspended in wait_sec(0.25)" );

		double wait2Elapsed = 0.0;
		for ( int t = 0; t < 200; ++t ) {
			wait2Elapsed += dt;
			r = rt.resumeCoroutine( cid, dt, &host );
			if ( r.status != RuntimeStatus::SuspendedWait ) {
				break;
			}
		}
		require( r.status == RuntimeStatus::Ok && nearD( r.returnValue.asFloat(), 30.0 ),
				 "coroutine completed after 0.25s with return value 30.0" );
		require( !rt.isCoroutineActive( cid ), "coroutine marked inactive after completion" );
		require( ecsBridge.events().size() == 3u && ecsBridge.events()[0].eventName == "stage_1" &&
					 ecsBridge.events()[1].eventName == "stage_2" && ecsBridge.events()[2].eventName == "stage_3",
				 "coroutine emitted all 3 stage events in order" );
		return { wait1Elapsed, wait2Elapsed };
	};

	const auto [w1_60, w2_60] = runAtHz( 60.0 );
	const auto [w1_120, w2_120] = runAtHz( 120.0 );
	require( nearD( w1_60, 0.5, 1e-4 ) && nearD( w1_120, 0.5, 1e-4 ),
			 "wait_sec(0.5) invariant across 60 Hz and 120 Hz" );
	require( nearD( w2_60, 0.25, 1e-4 ) && nearD( w2_120, 0.25, 1e-4 ),
			 "wait_sec(0.25) invariant across 60 Hz and 120 Hz" );

	std::cout << "[PASS] Suite 3: Cooperative Coroutines (yield / wait_sec) & 60/120 Hz Invariance\n";
}

// ============================================================================
// Suite 4: State-Preserving Hot-Reload & Instruction-Budget Sandbox
// ============================================================================

void runSuite4HotReloadAndSandbox() {
	OrraScriptCompiler compiler;

	static constexpr std::string_view kV1 = R"OS(
export let mut score: float = 10.0;
export let mut ticks: int = 0;
export let mut anchor: Vec3 = Vec3 { x: 1.0, y: 2.0, z: 3.0 };
let mut obsolete_counter: int = 7;

fn step(delta: float) -> float {
    ticks += 1;
    score += delta;
    anchor.x += delta;
    obsolete_counter += 1;
    return score;
}

fn read_anchor_x() -> float {
    return anchor.x;
}
)OS";

	static constexpr std::string_view kV2 = R"OS(
export let mut score: float = 0.0;
export let mut ticks: int = 0;
export let mut anchor: Vec3 = Vec3 { x: 0.0, y: 0.0, z: 0.0 };
export let mut bonus: float = 100.0;

fn step(delta: float) -> float {
    ticks += 1;
    score += delta * 2.0;
    anchor.x += delta;
    return score + bonus;
}

fn read_anchor_x() -> float {
    return anchor.x;
}

fn read_ticks() -> int {
    return ticks;
}
)OS";

	auto c1 = compiler.compile( kV1, "hot_v1.os" );
	require( c1.ok, "compile V1: " + formatDiagnostics( c1.diagnostics ) );

	OrraScriptRuntime rt;
	rt.loadModule( c1.module );

	const std::array<ScriptValue, 1> d5 = { ScriptValue::makeFloat( 5.0 ) };
	require( nearD( rt.call( "step", d5 ).returnValue.asFloat(), 15.0 ), "V1 step #1 -> 15.0" );
	require( nearD( rt.call( "step", d5 ).returnValue.asFloat(), 20.0 ), "V1 step #2 -> 20.0" );
	require( nearD( rt.call( "read_anchor_x" ).returnValue.asFloat(), 11.0 ), "V1 anchor.x == 11.0" );

	// Compile and hot-reload V2 (preserving score=20, ticks=2, anchor.x=11)
	auto c2 = compiler.compile( kV2, "hot_v2.os" );
	require( c2.ok, "compile V2: " + formatDiagnostics( c2.diagnostics ) );

	const HotReloadSummary sum = rt.hotReloadModule( c2.module );
	require( sum.ok, "hotReloadModule succeeded" );
	require( sum.preservedGlobals == 3u, "preserved 3 globals (score, ticks, anchor)" );
	require( sum.addedGlobals == 1u, "added 1 global (bonus)" );
	require( sum.droppedGlobals == 1u, "dropped 1 global (obsolete_counter)" );
	require( sum.typeChangedGlobals == 0u, "0 type-changed globals" );

	// Verify preserved state before stepping V2
	require( nearD( rt.call( "read_anchor_x" ).returnValue.asFloat(), 11.0 ), "V2 preserved anchor.x == 11.0" );
	require( rt.call( "read_ticks" ).returnValue.asInt() == 2, "V2 preserved ticks == 2" );

	// Verify new V2 logic operates on preserved state: score = 20 + 5*2 = 30, returns 30 + 100 = 130
	const auto stepV2 = rt.call( "step", d5 );
	require( stepV2.status == RuntimeStatus::Ok && nearD( stepV2.returnValue.asFloat(), 130.0 ),
			 "V2 step with preserved state == 130.0" );
	require( rt.call( "read_ticks" ).returnValue.asInt() == 3, "V2 ticks incremented to 3" );
	require( nearD( rt.call( "read_anchor_x" ).returnValue.asFloat(), 16.0 ), "V2 anchor.x == 16.0" );

	// Sandbox instruction-budget abort on infinite loop
	static constexpr std::string_view kInfiniteLoop = R"OS(
fn spin_forever() -> int {
    let mut i: int = 0;
    while true {
        i += 1;
    }
    return i;
}

fn healthy_after_abort(a: int, b: int) -> int {
    return a + b;
}
)OS";

	auto cInf = compiler.compile( kInfiniteLoop, "sandbox.os" );
	require( cInf.ok, "compile sandbox.os: " + formatDiagnostics( cInf.diagnostics ) );

	OrraScriptRuntime sbRt;
	sbRt.loadModule( cInf.module );

	const auto aborted = sbRt.call( "spin_forever", {}, nullptr, 2000ull );
	require( aborted.status == RuntimeStatus::InstructionBudgetExceeded,
			 "infinite loop aborted with InstructionBudgetExceeded" );
	require( aborted.instructionsExecuted == 2000ull, "exact instruction budget honored" );
	require( aborted.faultLine >= 3u && aborted.faultLine <= 6u, "faultLine points inside infinite while loop" );

	// Runtime cleanly recovers on subsequent valid calls
	const std::array<ScriptValue, 2> addArgs = { ScriptValue::makeInt( 19 ), ScriptValue::makeInt( 23 ) };
	const auto okAfter = sbRt.call( "healthy_after_abort", addArgs );
	require( okAfter.status == RuntimeStatus::Ok && okAfter.returnValue.asInt() == 42,
			 "runtime cleanly executes after sandbox abort" );

	std::cout << "[PASS] Suite 4: State-Preserving Hot-Reload & Instruction-Budget Sandbox\n";
}

// ============================================================================
// Suite 5: Exact file:line:col Structured Diagnostics (8 Distinct Errors)
// ============================================================================

void runSuite5Diagnostics() {
	OrraScriptCompiler compiler;

	auto expectDiag = [&]( std::string_view src, std::string_view file, DiagnosticCode expectedCode,
						   uint32_t expectedLine, uint32_t expectedCol, std::string_view label ) {
		auto r = compiler.compile( src, file );
		require( !r.ok && !r.diagnostics.empty(), std::string( label ) + " must fail to compile" );
		bool matched = false;
		for ( const auto& d : r.diagnostics ) {
			if ( d.code == expectedCode && d.file == file && d.line == expectedLine && d.col == expectedCol ) {
				matched = true;
				break;
			}
		}
		require( matched,
				 std::string( label ) + " expected " + std::string( file ) + ":" + std::to_string( expectedLine ) +
					 ":" + std::to_string( expectedCol ) + " [" + std::string( diagnosticCodeName( expectedCode ) ) +
					 "], got:\n" + formatDiagnostics( r.diagnostics ) );
	};

	// 1. Undeclared variable (line 2, col 12)
	expectDiag( "fn f() -> int {\n    return missing_var;\n}\n", "err1.os", DiagnosticCode::UndeclaredVariable, 2u,
				12u, "undeclared variable" );

	// 2. Immutability violation on `let` (line 3, col 7 -> '=' at col 7)
	expectDiag( "fn f() -> int {\n    let x = 10;\n    x = 20;\n    return x;\n}\n", "err2.os",
				DiagnosticCode::ImmutabilityViolation, 3u, 7u, "immutability violation" );

	// 3. Immutability violation on struct field (line 3, col 9 -> '=' at col 9)
	expectDiag( "fn f() -> float {\n    let v = Vec3 { x: 1.0, y: 2.0, z: 3.0 };\n    v.x = 5.0;\n    return v.x;\n}\n",
				"err2b.os", DiagnosticCode::ImmutabilityViolation, 3u, 9u, "immutable struct field mutation" );

	// 4. Type mismatch (line 2, col 9 -> 'x' in let x: float = true;)
	expectDiag( "fn f() -> float {\n    let x: float = true;\n    return x;\n}\n", "err3.os",
				DiagnosticCode::TypeMismatch, 2u, 9u, "type mismatch" );

	// 5. Wrong argument count (line 2, col 15 -> '(' in add(1.0))
	expectDiag( "fn add(a: float, b: float) -> float { return a + b; }\nfn g() -> float { return add(1.0); }\n",
				"err4.os", DiagnosticCode::WrongArgumentCount, 2u, 29u, "wrong argument count" );

	// 6. Non-boolean condition (line 2, col 8 -> '42' in if 42 {)
	expectDiag( "fn f() -> int {\n    if 42 { return 1; }\n    return 0;\n}\n", "err5.os",
				DiagnosticCode::NonBooleanCondition, 2u, 8u, "non-boolean condition" );

	// 7. Break / continue outside loop (line 2, col 5)
	expectDiag( "fn f() {\n    break;\n}\n", "err6a.os", DiagnosticCode::BreakOutsideLoop, 2u, 5u,
				"break outside loop" );
	expectDiag( "fn f() {\n    continue;\n}\n", "err6b.os", DiagnosticCode::ContinueOutsideLoop, 2u, 5u,
				"continue outside loop" );

	// 8. Invalid struct field name (line 3, col 14 -> 'w' in v.w)
	expectDiag( "fn f() -> float {\n    let v = Vec3 { x: 1.0, y: 2.0, z: 3.0 };\n    return v.w;\n}\n", "err7.os",
				DiagnosticCode::InvalidFieldName, 3u, 14u, "invalid struct field" );

	// 9. Syntax error (missing ';', line 3, col 1 -> '}')
	expectDiag( "fn f() -> int {\n    return 5\n}\n", "err8.os", DiagnosticCode::ParseUnexpectedToken, 3u, 1u,
				"syntax error missing semicolon" );

	std::cout << "[PASS] Suite 5: Exact file:line:col Structured Diagnostics (9 Error Cases)\n";
}

// ============================================================================
// Suite 6: Zero Steady-State Heap Allocations Across 10,000 VM Invocations
// ============================================================================

void runSuite6VmZeroAlloc() {
	engine::ecs::Registry world;
	const engine::ecs::Entity e = world.create();
	require( world.bind( 42u, e ), "bind entity 42" );
	require( world.attach( e, test_ecs::HealthComponent{ 100.0f, 100.0f } ), "attach Health" );

	ReflectedEcsBridge ecsBridge( world, 16u );
	ecsBridge.bindReflectedComponent<test_ecs::HealthComponent>();
	const ScriptHostBridge host = ecsBridge.asHostBridge();

	static constexpr std::string_view kHotScript = R"OS(
fn hot_step(ent: int, x: float, y: float) -> float {
    let mut v = Vec3 { x: x, y: y, z: 1.0 };
    v.z = sqrt(v.x * v.x + v.y * v.y);
    let arr = [1.0, 2.0, 3.0, 4.0];
    let mut acc: float = 0.0;
    for i in 0..4 {
        acc += arr[i];
    }
    let hp = ecs_get(ent, "Health", "hp");
    let next_hp = clamp(hp - 0.001, 1.0, 100.0);
    ecs_set(ent, "Health", "hp", next_hp);
    emit_event("tick_ok", ent, acc);
    return len3(v) + acc + next_hp;
}
)OS";

	OrraScriptCompiler compiler;
	auto compiled = compiler.compile( kHotScript, "hot_vm.os" );
	require( compiled.ok, "compile hot_vm.os: " + formatDiagnostics( compiled.diagnostics ) );

	OrraScriptRuntime rt;
	rt.loadModule( compiled.module, &host );
	const auto fnIdx = rt.findFunction( "hot_step" );
	require( fnIdx.has_value(), "find hot_step function index" );

	// Warm-up call
	{
		const std::array<ScriptValue, 3> args = {
			ScriptValue::makeInt( 42 ),
			ScriptValue::makeFloat( 3.0 ),
			ScriptValue::makeFloat( 4.0 ),
		};
		const auto r0 = rt.callByIndex( *fnIdx, args, &host );
		require( r0.status == RuntimeStatus::Ok, "warm-up hot_step ok" );
	}

	double checksum = 0.0;
	uint64_t allocs = 0ull;
	{
		ScopedZeroAllocGuard guard;
		for ( int i = 0; i < 10000; ++i ) {
			const std::array<ScriptValue, 3> args = {
				ScriptValue::makeInt( 42 ),
				ScriptValue::makeFloat( 3.0 ),
				ScriptValue::makeFloat( 4.0 ),
			};
			const auto r = rt.callByIndex( *fnIdx, args, &host );
			if ( r.status != RuntimeStatus::Ok ) {
				allocs = 999999ull;
				break;
			}
			checksum += r.returnValue.asFloat();
		}
		allocs = guard.finishAndReadCount();
	}

	require( allocs == 0ull, "expected 0 heap allocations across 10,000 VM calls, got " + std::to_string( allocs ) );
	require( std::isfinite( checksum ) && checksum > 100000.0, "10,000 VM calls produced valid checksum" );
	require( ecsBridge.totalEventsEmitted() == 10001ull, "all 10,001 events counted without allocating" );

	std::cout << "[PASS] Suite 6: Zero Steady-State Heap Allocations Across 10,000 VM Invocations\n";
}

// ============================================================================
// Suite 7: Gameplay Execution NodeGraph + Script Interop + Codegen + Zero Alloc
// ============================================================================

struct MockGameplayWorld {
	engine::ecs::Registry ecs{};
	ReflectedEcsBridge ecsBridge;
	OrraScriptRuntime* scriptRt = nullptr;
	uint32_t damageFnIdx = 0u;
	uint32_t loopFnIdx = 0u;
	bool hasDamageFn = false;
	bool hasLoopFn = false;

	bool rayShouldHit = false;
	float rayHitDist = 2.5f;
	uint32_t rayHitEntity = 200u;

	uint64_t raycastCalls = 0ull;
	uint64_t impulseCalls = 0ull;
	float lastImpulseX = 0.0f;
	float lastImpulseY = 0.0f;
	float lastImpulseZ = 0.0f;
	uint64_t eventCalls = 0ull;
	std::string_view lastEventName{};
	uint32_t lastEventEntity = 0u;
	float lastEventPayload = 0.0f;
	uint64_t trueBranchEvents = 0ull;
	uint64_t falseBranchEvents = 0ull;
	uint64_t animCalls = 0ull;
	std::string_view lastAnimTrigger{};
	float lastAnimBlend = 0.0f;
	uint64_t scriptCalls = 0ull;

	MockGameplayWorld() : ecsBridge( ecs, 64u ) {
		ecsBridge.bindReflectedComponent<test_ecs::HealthComponent>();
		ecsBridge.bindReflectedComponent<test_ecs::MotionComponent>();
	}

	[[nodiscard]] GameplayHostBridge asGameplayBridge() noexcept {
		GameplayHostBridge b{};
		b.userData = this;
		b.getComponent = []( void* ud, uint32_t entityId, std::string_view comp, std::string_view fld,
							 float& outVal ) noexcept -> bool {
			auto* self = static_cast<MockGameplayWorld*>( ud );
			const ScriptHostBridge sh = self->ecsBridge.asHostBridge();
			double d = 0.0;
			const bool ok = sh.ecsGet( sh.userData, static_cast<int64_t>( entityId ), comp, fld, d );
			outVal = static_cast<float>( d );
			return ok;
		};
		b.setComponent = []( void* ud, uint32_t entityId, std::string_view comp, std::string_view fld,
							 float val ) noexcept -> bool {
			auto* self = static_cast<MockGameplayWorld*>( ud );
			const ScriptHostBridge sh = self->ecsBridge.asHostBridge();
			return sh.ecsSet( sh.userData, static_cast<int64_t>( entityId ), comp, fld, static_cast<double>( val ) );
		};
		b.getComponentChecked = []( void* ud, uint32_t entityId, std::string_view comp, std::string_view fld,
									float& outVal ) noexcept -> engine::core::extensibility::EcsAccessStatus {
			auto* self = static_cast<MockGameplayWorld*>( ud );
			const ScriptHostBridge sh = self->ecsBridge.asHostBridge();
			double d = 0.0;
			const auto st = sh.ecsGetChecked( sh.userData, static_cast<int64_t>( entityId ), comp, fld, d );
			outVal = static_cast<float>( d );
			return st;
		};
		b.setComponentChecked = []( void* ud, uint32_t entityId, std::string_view comp, std::string_view fld,
									float val ) noexcept -> engine::core::extensibility::EcsAccessStatus {
			auto* self = static_cast<MockGameplayWorld*>( ud );
			const ScriptHostBridge sh = self->ecsBridge.asHostBridge();
			return sh.ecsSetChecked( sh.userData, static_cast<int64_t>( entityId ), comp, fld,
									 static_cast<double>( val ) );
		};
		b.hasComponent = []( void* ud, uint32_t entityId, std::string_view comp,
							 std::string_view fld ) noexcept -> bool {
			auto* self = static_cast<MockGameplayWorld*>( ud );
			const ScriptHostBridge sh = self->ecsBridge.asHostBridge();
			return sh.ecsHasComponent( sh.userData, static_cast<int64_t>( entityId ), comp, fld );
		};
		b.emitEvent = []( void* ud, std::string_view evName, uint32_t entityId, float payload ) noexcept -> bool {
			auto* self = static_cast<MockGameplayWorld*>( ud );
			++self->eventCalls;
			self->lastEventName = evName;
			self->lastEventEntity = entityId;
			self->lastEventPayload = payload;
			if ( evName == "branch_true" ) {
				++self->trueBranchEvents;
			} else if ( evName == "branch_false" ) {
				++self->falseBranchEvents;
			}
			return true;
		};
		b.applyImpulse = []( void* ud, uint32_t entityId, float x, float y, float z ) noexcept -> bool {
			auto* self = static_cast<MockGameplayWorld*>( ud );
			(void)entityId;
			++self->impulseCalls;
			self->lastImpulseX = x;
			self->lastImpulseY = y;
			self->lastImpulseZ = z;
			return true;
		};
		b.raycastQuery = []( void* ud, float ox, float oy, float oz, float dx, float dy, float dz, float maxDist,
							 float& outDist, uint32_t& outEnt ) noexcept -> bool {
			auto* self = static_cast<MockGameplayWorld*>( ud );
			(void)ox;
			(void)oy;
			(void)oz;
			(void)dx;
			(void)dy;
			(void)dz;
			++self->raycastCalls;
			if ( self->rayShouldHit && self->rayHitDist <= maxDist ) {
				outDist = self->rayHitDist;
				outEnt = self->rayHitEntity;
				return true;
			}
			return false;
		};
		b.playAnimTrigger = []( void* ud, uint32_t entityId, std::string_view trig, float blend ) noexcept -> bool {
			auto* self = static_cast<MockGameplayWorld*>( ud );
			(void)entityId;
			++self->animCalls;
			self->lastAnimTrigger = trig;
			self->lastAnimBlend = blend;
			return true;
		};
		b.callScript = []( void* ud, std::string_view fnName, const float* args, uint32_t argCount,
						   float& outRes ) noexcept -> bool {
			auto* self = static_cast<MockGameplayWorld*>( ud );
			if ( !self->scriptRt ) {
				return false;
			}
			++self->scriptCalls;
			uint32_t fnIdx = 0u;
			if ( fnName == "compute_trap_damage" && self->hasDamageFn ) {
				fnIdx = self->damageFnIdx;
			} else if ( fnName == "loop_accum" && self->hasLoopFn ) {
				fnIdx = self->loopFnIdx;
			} else {
				const auto opt = self->scriptRt->findFunction( fnName );
				if ( !opt.has_value() ) {
					return false;
				}
				fnIdx = *opt;
			}
			std::array<ScriptValue, 8> svArgs{};
			const uint32_t cnt = ( argCount < 8u ) ? argCount : 8u;
			for ( uint32_t i = 0u; i < cnt; ++i ) {
				svArgs[i] = ScriptValue::makeFloat( static_cast<double>( args[i] ) );
			}
			const auto res = self->scriptRt->callByIndex( fnIdx, std::span<const ScriptValue>( svArgs.data(), cnt ) );
			if ( res.status != RuntimeStatus::Ok ) {
				return false;
			}
			outRes = static_cast<float>( res.returnValue.asFloat() );
			return true;
		};
		return b;
	}
};

void runSuite7GameplayNodeGraph() {
	// Compile real OrraScript module to invoke directly from NodeGraph `call_script` & `for_loop`!
	static constexpr std::string_view kTrapScript = R"OS(
fn compute_trap_damage(cur_hp: float, scale: float) -> float {
    return clamp(cur_hp * 0.25 * scale, 5.0, 50.0);
}

fn loop_accum(idx: float, acc: float, delta: float) -> float {
    return acc + delta * (idx + 1.0);
}
)OS";

	OrraScriptCompiler scriptCompiler;
	auto scriptMod = scriptCompiler.compile( kTrapScript, "trap_logic.os" );
	require( scriptMod.ok, "compile trap_logic.os: " + formatDiagnostics( scriptMod.diagnostics ) );

	OrraScriptRuntime scriptRt;
	scriptRt.loadModule( scriptMod.module );
	const auto dmgFn = scriptRt.findFunction( "compute_trap_damage" );
	const auto loopFn = scriptRt.findFunction( "loop_accum" );
	require( dmgFn.has_value() && loopFn.has_value(), "locate trap script functions" );

	// 7A: Full multi-node gameplay trigger graph
	static constexpr std::string_view kTriggerGraphJson = R"JSON({
  "version": 1,
  "name": "TrapTriggerGraph",
  "domain": "gameplay",
  "inputs": {
    "origin": "float3",
    "dir": "float3",
    "max_dist": "float",
    "target_id": "uint",
    "reset_latch": "bool",
    "dt": "float",
    "damage_scale": "float",
    "impulse_vec": "float3"
  },
  "nodes": [
    { "id": "ray_hit", "op": "raycast_query", "args": ["origin", "dir", "max_dist"] },
    { "id": "hit_gate", "op": "branch", "args": ["ray_hit", true, false] },
    { "id": "latched", "op": "do_once", "args": ["hit_gate", "reset_latch"] },
    { "id": "armed_delay", "op": "delay", "args": ["latched", 0.5, "dt"] },
    { "id": "cur_hp", "op": "get_component", "args": ["target_id"], "params": { "component": "Health", "field": "hp" } },
    { "id": "script_dmg", "op": "call_script", "args": ["armed_delay", "cur_hp", "damage_scale"], "params": { "function": "compute_trap_damage" } },
    { "id": "next_hp", "op": "sub", "args": ["cur_hp", "script_dmg"] },
    { "id": "write_hp", "op": "set_component", "args": ["armed_delay", "target_id", "next_hp"], "params": { "component": "Health", "field": "hp" } },
    { "id": "push_body", "op": "apply_impulse", "args": ["armed_delay", "target_id", "impulse_vec"] },
    { "id": "fire_ev", "op": "emit_event", "args": ["armed_delay", "target_id", "script_dmg"], "params": { "event": "trap_triggered" } },
    { "id": "play_hit", "op": "play_anim_trigger", "args": ["armed_delay", "target_id", 0.15], "params": { "trigger": "stagger_back" } },
    { "id": "action_seq", "op": "sequence", "args": ["push_body", "fire_ev", "write_hp", "play_hit", "script_dmg"] }
  ],
  "outputs": {
    "fired": "action_seq",
    "delay_done": "armed_delay",
    "ray_detected": "ray_hit",
    "damage_dealt": "script_dmg"
  }
})JSON";

	GraphCompiler graphCompiler;
	auto compiledRes = graphCompiler.compileFromJson( kTriggerGraphJson );
	require( bool( compiledRes ),
			 "compile TrapTriggerGraph: " + ( compiledRes ? "" : compiledRes.error().format() ) );
	const CompiledGraph& compiled = compiledRes.value();
	require( compiled.ast.hasGameplayExecNodes, "hasGameplayExecNodes == true" );
	require( compiled.ssa.gameplayStateCount == 3u, "3 stateful gameplay nodes (raycast, do_once, delay)" );

	// Audit generated C++20 source quality
	const std::string& cpp = compiled.codegen.cppHeader;
	require( cpp.find( "struct GameplayState {" ) != std::string::npos, "codegen emits GameplayState" );
	require( cpp.find( "const ::engine::graph::GameplayHostBridge& host" ) != std::string::npos,
			 "codegen accepts GameplayHostBridge" );
	require( cpp.find( "host.raycastQuery(" ) != std::string::npos, "codegen emits raycastQuery" );
	require( cpp.find( "host.applyImpulse(" ) != std::string::npos, "codegen emits applyImpulse" );
	require( cpp.find( "host.emitEvent(" ) != std::string::npos, "codegen emits emitEvent" );
	require( cpp.find( "host.callScript(" ) != std::string::npos, "codegen emits callScript" );
	require( cpp.find( "host.getComponent(" ) != std::string::npos, "codegen emits getComponent" );
	require( cpp.find( "host.setComponent(" ) != std::string::npos, "codegen emits setComponent" );
	require( cpp.find( "host.playAnimTrigger(" ) != std::string::npos, "codegen emits playAnimTrigger" );
	require( cpp.find( "std::string_view(\"compute_trap_damage\")" ) != std::string::npos,
			 "codegen embeds validated script function symbol" );
	require( cpp.find( "evaluateBatch" ) == std::string::npos, "gameplay graph omits incompatible NEON batch" );

	// Execute interpreted TrapTriggerGraph at 60 Hz and 120 Hz (tick-rate invariance proof!)
	GraphInterpreter interp;
	auto runTriggerAtHz = [&]( float hz ) -> int {
		MockGameplayWorld w;
		w.scriptRt = &scriptRt;
		w.damageFnIdx = *dmgFn;
		w.hasDamageFn = true;
		w.rayShouldHit = false;
		const engine::ecs::Entity tgt = w.ecs.create();
		require( w.ecs.bind( 200u, tgt ), "bind target 200" );
		require( w.ecs.attach( tgt, test_ecs::HealthComponent{ 100.0f, 100.0f } ), "attach target Health" );

		auto prep = interp.prepareGameplayRuntime( compiled );
		require( bool( prep ), "prepareGameplayRuntime" );
		GameplayRuntimeInstance inst = std::move( prep ).value();

		const uint32_t inOrigin = *inst.findInputIndex( "origin" );
		const uint32_t inDir = *inst.findInputIndex( "dir" );
		const uint32_t inMaxDist = *inst.findInputIndex( "max_dist" );
		const uint32_t inTarget = *inst.findInputIndex( "target_id" );
		const uint32_t inReset = *inst.findInputIndex( "reset_latch" );
		const uint32_t inDt = *inst.findInputIndex( "dt" );
		const uint32_t inScale = *inst.findInputIndex( "damage_scale" );
		const uint32_t inImp = *inst.findInputIndex( "impulse_vec" );

		const uint32_t outFired = *inst.findOutputIndex( "fired" );
		const uint32_t outDelay = *inst.findOutputIndex( "delay_done" );
		const uint32_t outDmg = *inst.findOutputIndex( "damage_dealt" );

		const float dt = 1.0f / hz;
		inst.setInput( inOrigin, LiteralValue::makeFloat3( 0.0f, 1.0f, 0.0f ) );
		inst.setInput( inDir, LiteralValue::makeFloat3( 0.0f, 0.0f, 1.0f ) );
		inst.setInput( inMaxDist, LiteralValue::makeFloat( 10.0f ) );
		inst.setInput( inTarget, LiteralValue::makeUint( 200u ) );
		inst.setInput( inReset, LiteralValue::makeBool( false ) );
		inst.setInput( inDt, LiteralValue::makeFloat( dt ) );
		inst.setInput( inScale, LiteralValue::makeFloat( 1.2f ) );
		inst.setInput( inImp, LiteralValue::makeFloat3( 0.0f, 5.0f, -12.0f ) );

		const GameplayHostBridge bridge = w.asGameplayBridge();

		// Pre-hit tick: ray misses -> nothing fires
		GraphInterpreter::stepGameplay( inst, bridge );
		require( !inst.output( outFired ).b && w.impulseCalls == 0ull && w.eventCalls == 0ull && w.scriptCalls == 0ull,
				 "no actions fire when ray misses" );

		// Ray hits -> latches do_once & arms 0.5s delay
		w.rayShouldHit = true;
		int firedAtTick = -1;
		for ( int tick = 1; tick <= 120; ++tick ) {
			GraphInterpreter::stepGameplay( inst, bridge );
			if ( inst.output( outDelay ).b ) {
				require( firedAtTick < 0, "do_once + delay fires only once before reset" );
				firedAtTick = tick;
				require( inst.output( outFired ).b, "sequence succeeded on fire tick" );
				require( nearD( inst.output( outDmg ).f32, 30.0, 1e-4 ),
						 "call_script compute_trap_damage(100, 1.2) == 30.0" );
			}
		}

		require( firedAtTick > 0, "delay fired within simulation window" );
		require( w.impulseCalls == 1ull && nearD( w.lastImpulseY, 5.0 ) && nearD( w.lastImpulseZ, -12.0 ),
				 "apply_impulse fired once with exact vector" );
		require( w.eventCalls == 1ull && w.lastEventName == "trap_triggered" && w.lastEventEntity == 200u &&
					 nearD( w.lastEventPayload, 30.0 ),
				 "emit_event fired once with script damage payload" );
		require( w.animCalls == 1ull && w.lastAnimTrigger == "stagger_back" && nearD( w.lastAnimBlend, 0.15 ),
				 "play_anim_trigger fired once" );
		require( w.scriptCalls == 1ull, "call_script fired once" );
		const auto* hp = w.ecs.get<test_ecs::HealthComponent>( tgt );
		require( hp != nullptr && nearD( hp->hp, 70.0 ), "set_component updated ECS Health.hp to 70.0" );

		// Reset do_once latch and verify it can arm and fire a second time
		inst.setInput( inReset, LiteralValue::makeBool( true ) );
		GraphInterpreter::stepGameplay( inst, bridge );
		inst.setInput( inReset, LiteralValue::makeBool( false ) );
		for ( int tick = 0; tick < 80; ++tick ) {
			GraphInterpreter::stepGameplay( inst, bridge );
		}
		require( w.impulseCalls == 2ull && w.scriptCalls == 2ull, "do_once reset allows second firing" );
		return firedAtTick;
	};

	const int tick60 = runTriggerAtHz( 60.0f );
	const int tick120 = runTriggerAtHz( 120.0f );
	const double elapsed60 = static_cast<double>( tick60 ) / 60.0;
	const double elapsed120 = static_cast<double>( tick120 ) / 120.0;
	require( tick60 == 30 && tick120 == 60, "delay(0.5s) fires on tick 30 @ 60 Hz and tick 60 @ 120 Hz" );
	require( nearD( elapsed60, 0.5, 1e-4 ) && nearD( elapsed120, 0.5, 1e-4 ) && nearD( elapsed60, elapsed120, 1e-4 ),
			 "delay is strictly tick-rate invariant" );

	// 7B: Branch side-effect gating + Gate + Counter + ForLoop (domain == behavior)
	static constexpr std::string_view kControlGraphJson = R"JSON({
  "version": 1,
  "name": "BehaviorControlGraph",
  "domain": "behavior",
  "inputs": {
    "cond": "bool",
    "entity_id": "uint",
    "gate_enter": "bool",
    "gate_open": "bool",
    "gate_close": "bool",
    "cnt_inc": "bool",
    "cnt_reset": "bool",
    "loop_exec": "bool",
    "loop_count": "uint"
  },
  "nodes": [
    { "id": "ev_true", "op": "emit_event", "args": [true, "entity_id", 1.0], "params": { "event": "branch_true" } },
    { "id": "ev_false", "op": "emit_event", "args": [true, "entity_id", 2.0], "params": { "event": "branch_false" } },
    { "id": "br_side", "op": "branch", "args": ["cond", "ev_true", "ev_false"] },
    { "id": "g_node", "op": "gate", "args": ["gate_enter", "gate_open", "gate_close"], "params": { "start_open": false } },
    { "id": "c_node", "op": "counter", "args": ["cnt_inc", "cnt_reset", { "uint": 2 }] },
    { "id": "l_fixed", "op": "for_loop", "args": ["loop_exec", "loop_count", 1.0, 2.5], "params": { "max_iterations": 4 } },
    { "id": "l_script", "op": "for_loop", "args": ["loop_exec", "loop_count", 0.0, 2.0], "params": { "max_iterations": 5, "function": "loop_accum" } }
  ],
  "outputs": {
    "branch_out": "br_side",
    "gate_out": "g_node",
    "count_out": "c_node",
    "loop_fixed": "l_fixed",
    "loop_scripted": "l_script"
  }
})JSON";

	auto ctrlRes = graphCompiler.compileFromJson( kControlGraphJson );
	require( bool( ctrlRes ), "compile BehaviorControlGraph: " + ( ctrlRes ? "" : ctrlRes.error().format() ) );
	const CompiledGraph& ctrlGraph = ctrlRes.value();

	// Verify generated C++20 branch-guard gating around ev_true / ev_false
	require( ctrlGraph.codegen.cppHeader.find( "if ((source.cond))" ) != std::string::npos,
			 "codegen emits true-arm branch guard" );
	require( ctrlGraph.codegen.cppHeader.find( "if (!(source.cond))" ) != std::string::npos,
			 "codegen emits false-arm branch guard" );

	{
		MockGameplayWorld w;
		w.scriptRt = &scriptRt;
		w.loopFnIdx = *loopFn;
		w.hasLoopFn = true;
		const GameplayHostBridge bridge = w.asGameplayBridge();

		auto prep = interp.prepareGameplayRuntime( ctrlGraph );
		require( bool( prep ), "prepare BehaviorControlGraph" );
		GameplayRuntimeInstance inst = std::move( prep ).value();

		const uint32_t inCond = *inst.findInputIndex( "cond" );
		const uint32_t inEnt = *inst.findInputIndex( "entity_id" );
		const uint32_t inGE = *inst.findInputIndex( "gate_enter" );
		const uint32_t inGO = *inst.findInputIndex( "gate_open" );
		const uint32_t inGC = *inst.findInputIndex( "gate_close" );
		const uint32_t inCI = *inst.findInputIndex( "cnt_inc" );
		const uint32_t inCR = *inst.findInputIndex( "cnt_reset" );
		const uint32_t inLE = *inst.findInputIndex( "loop_exec" );
		const uint32_t inLC = *inst.findInputIndex( "loop_count" );

		const uint32_t outGate = *inst.findOutputIndex( "gate_out" );
		const uint32_t outCnt = *inst.findOutputIndex( "count_out" );
		const uint32_t outLF = *inst.findOutputIndex( "loop_fixed" );
		const uint32_t outLS = *inst.findOutputIndex( "loop_scripted" );

		inst.setInput( inEnt, LiteralValue::makeUint( 7u ) );

		// Tick 1: cond=true -> ONLY branch_true fires; gate closed; counter += 2 -> 2; loop capped at max_iterations=4
		// l_fixed = 1.0 + 4 * 2.5 = 11.0; l_script (max 5): sum_{i=0..4} 2*(i+1) = 2*(1+2+3+4+5) = 30.0
		inst.setInput( inCond, LiteralValue::makeBool( true ) );
		inst.setInput( inGE, LiteralValue::makeBool( true ) );
		inst.setInput( inGO, LiteralValue::makeBool( false ) );
		inst.setInput( inGC, LiteralValue::makeBool( false ) );
		inst.setInput( inCI, LiteralValue::makeBool( true ) );
		inst.setInput( inCR, LiteralValue::makeBool( false ) );
		inst.setInput( inLE, LiteralValue::makeBool( true ) );
		inst.setInput( inLC, LiteralValue::makeUint( 99u ) );
		GraphInterpreter::stepGameplay( inst, bridge );
		require( w.trueBranchEvents == 1ull && w.falseBranchEvents == 0ull,
				 "branch side-effect gating executed ONLY true arm" );
		require( !inst.output( outGate ).b, "gate starts closed" );
		require( inst.output( outCnt ).u32 == 2u, "counter incremented by step 2" );
		require( nearD( inst.output( outLF ).f32, 11.0 ), "for_loop deterministic max_iterations=4 cap -> 11.0" );
		require( nearD( inst.output( outLS ).f32, 30.0 ), "for_loop script body max_iterations=5 -> 30.0" );

		// Tick 2: cond=false -> ONLY branch_false fires; open gate; counter += 2 -> 4
		inst.setInput( inCond, LiteralValue::makeBool( false ) );
		inst.setInput( inGO, LiteralValue::makeBool( true ) );
		inst.setInput( inLE, LiteralValue::makeBool( false ) );
		GraphInterpreter::stepGameplay( inst, bridge );
		require( w.trueBranchEvents == 1ull && w.falseBranchEvents == 1ull,
				 "branch side-effect gating executed ONLY false arm" );
		require( inst.output( outGate ).b, "gate opened on openPulse" );
		require( inst.output( outCnt ).u32 == 4u, "counter incremented to 4" );

		// Tick 3: close gate + reset counter
		inst.setInput( inGO, LiteralValue::makeBool( false ) );
		inst.setInput( inGC, LiteralValue::makeBool( true ) );
		inst.setInput( inCI, LiteralValue::makeBool( false ) );
		inst.setInput( inCR, LiteralValue::makeBool( true ) );
		GraphInterpreter::stepGameplay( inst, bridge );
		require( !inst.output( outGate ).b, "gate closed on closePulse" );
		require( inst.output( outCnt ).u32 == 0u, "counter reset to 0" );
	}

	// 7C: Security & Validation Negative Controls
	{
		static constexpr std::string_view kInjectedParam = R"JSON({
  "version": 1, "name": "BadInjectGraph", "domain": "gameplay",
  "inputs": { "go": "bool" },
  "nodes": [
    { "id": "s", "op": "call_script", "args": ["go"], "params": { "function": "evil(); system(\"x\")" } }
  ],
  "outputs": { "out": "s" }
})JSON";
		auto r = graphCompiler.compileFromJson( kInjectedParam );
		require( !r && r.error().code == CompileErrorCode::HostCodeInjection,
				 "host code injection in gameplay params rejected" );

		static constexpr std::string_view kWrongDomain = R"JSON({
  "version": 1, "name": "WrongDomGraph", "domain": "shader",
  "inputs": { "go": "bool", "ent": "uint" },
  "nodes": [
    { "id": "e", "op": "emit_event", "args": ["go", "ent", 1.0], "params": { "event": "hit" } }
  ],
  "outputs": { "out": "e" }
})JSON";
		auto r2 = graphCompiler.compileFromJson( kWrongDomain );
		require( !r2 && ( r2.error().code == CompileErrorCode::GpuNotSupported ||
						  r2.error().code == CompileErrorCode::SchemaError ),
				 "gameplay node rejected in shader domain" );

		static constexpr std::string_view kMissingRequiredParam = R"JSON({
  "version": 1, "name": "MissingParamGraph", "domain": "gameplay",
  "inputs": { "go": "bool" },
  "nodes": [
    { "id": "s", "op": "call_script", "args": ["go"] }
  ],
  "outputs": { "out": "s" }
})JSON";
		auto r3 = graphCompiler.compileFromJson( kMissingRequiredParam );
		require( !r3 && r3.error().code == CompileErrorCode::SchemaError,
				 "call_script without params.function rejected" );
	}

	// 7D: Zero Steady-State Heap Allocations Across 10,000 Gameplay Graph Ticks
	//     (including live call_script -> OrraScriptRuntime + ECS read/write!)
	{
		MockGameplayWorld w;
		w.scriptRt = &scriptRt;
		w.damageFnIdx = *dmgFn;
		w.hasDamageFn = true;
		w.rayShouldHit = true;
		const engine::ecs::Entity tgt = w.ecs.create();
		require( w.ecs.bind( 200u, tgt ), "bind hot target 200" );
		require( w.ecs.attach( tgt, test_ecs::HealthComponent{ 100.0f, 100.0f } ), "attach hot Health" );

		auto prep = interp.prepareGameplayRuntime( compiled );
		require( bool( prep ), "prepare zero-alloc TrapTriggerGraph" );
		GameplayRuntimeInstance inst = std::move( prep ).value();

		const uint32_t inOrigin = *inst.findInputIndex( "origin" );
		const uint32_t inDir = *inst.findInputIndex( "dir" );
		const uint32_t inMaxDist = *inst.findInputIndex( "max_dist" );
		const uint32_t inTarget = *inst.findInputIndex( "target_id" );
		const uint32_t inReset = *inst.findInputIndex( "reset_latch" );
		const uint32_t inDt = *inst.findInputIndex( "dt" );
		const uint32_t inScale = *inst.findInputIndex( "damage_scale" );
		const uint32_t inImp = *inst.findInputIndex( "impulse_vec" );
		const uint32_t outDmg = *inst.findOutputIndex( "damage_dealt" );

		inst.setInput( inOrigin, LiteralValue::makeFloat3( 0.0f, 1.0f, 0.0f ) );
		inst.setInput( inDir, LiteralValue::makeFloat3( 0.0f, 0.0f, 1.0f ) );
		inst.setInput( inMaxDist, LiteralValue::makeFloat( 10.0f ) );
		inst.setInput( inTarget, LiteralValue::makeUint( 200u ) );
		inst.setInput( inReset, LiteralValue::makeBool( true ) );
		inst.setInput( inDt, LiteralValue::makeFloat( 0.5f ) );
		inst.setInput( inScale, LiteralValue::makeFloat( 1.0f ) );
		inst.setInput( inImp, LiteralValue::makeFloat3( 1.0f, 2.0f, 3.0f ) );

		const GameplayHostBridge bridge = w.asGameplayBridge();

		// Warm-up tick
		GraphInterpreter::stepGameplay( inst, bridge );
		require( w.scriptCalls == 1ull, "warm-up gameplay tick invoked OrraScript" );

		double dmgSum = 0.0;
		uint64_t allocs = 0ull;
		{
			ScopedZeroAllocGuard guard;
			for ( int i = 0; i < 10000; ++i ) {
				GraphInterpreter::stepGameplay( inst, bridge );
				dmgSum += static_cast<double>( inst.output( outDmg ).f32 );
			}
			allocs = guard.finishAndReadCount();
		}

		require( allocs == 0ull,
				 "expected 0 heap allocations across 10,000 gameplay graph ticks, got " + std::to_string( allocs ) );
		require( w.scriptCalls == 10001ull && w.impulseCalls == 10001ull && w.eventCalls == 10001ull &&
					 w.animCalls == 10001ull,
				 "all 10,001 gameplay ticks executed full ECS + impulse + event + anim + OrraScript pipeline" );
		require( std::isfinite( dmgSum ) && dmgSum > 0.0, "gameplay graph ticks produced valid output sum" );
	}

	std::cout << "[PASS] Suite 7: Gameplay Execution NodeGraph, Codegen, Invariance & Zero-Alloc Proof\n";
}

// ============================================================================
// Suite 8: Unified SandboxedScriptVm Gameplay Lowering & Binary Serialization
// ============================================================================

void runSuite8UnifiedSandboxedVm() {
	using namespace engine::core::extensibility;

	// 8A: Lower a FULL gameplay OrraScript (structs, arrays, globals, ECS, EventBus, wait_sec)
	//     directly to VmProgram, binary round-trip it, and execute on standalone SandboxedScriptVm!
	static constexpr std::string_view kFullGameplayScript = R"OS(
let mut g_bonus: float = 5.0;

fn gameplay_combo(ent: int) -> float {
    let mut v = Vec3 { x: 3.0, y: 4.0, z: 0.0 };
    let arr = [1.0, 2.0, 3.0];
    let mut sum: float = 0.0;
    for i in 0..len(arr) {
        sum += arr[i];
    }
    let hp = ecs_get(ent, "Health", "hp");
    wait_sec(0.1);
    let next_hp = hp - (len3(v) + sum + g_bonus);
    ecs_set(ent, "Health", "hp", next_hp);
    emit_event("combo_done", ent, next_hp);
    return next_hp;
}
)OS";

	OrraScriptCompiler compiler;
	auto compEff = compiler.compileEffect( std::string( kFullGameplayScript ), "unified_vm.os" );
	auto compRes = compEff.run( engine::fx::Unit{} );
	require( bool( compRes ), "compileEffect succeeded" );
	const CompiledScriptModule& mod = compRes.value();

	// Module's canonical vmProgram must be populated & round-trip cleanly
	require( !mod.vmProgram.code.empty(), "CompiledScriptModule has canonical vmProgram" );
	{
		const auto modBytes = serializeVmProgram( mod.vmProgram );
		auto modDecoded = deserializeVmProgram( modBytes );
		require( bool( modDecoded ) && modDecoded.value() == mod.vmProgram,
				 "full module VmProgram binary serialize/deserialize round-trip" );
	}

	auto standaloneOpt = OrraScriptCompiler::lowerFunctionToSandboxedVm( mod, "gameplay_combo" );
	require( standaloneOpt.has_value(), "lowerFunctionToSandboxedVm lowers full gameplay function" );
	const auto standaloneBytes = serializeVmProgram( *standaloneOpt );
	auto standaloneDecoded = deserializeVmProgram( standaloneBytes );
	require( bool( standaloneDecoded ) && standaloneDecoded.value() == *standaloneOpt,
			 "standalone gameplay VmProgram binary round-trip" );

	// Execute standalone lowered VmProgram directly on SandboxedScriptVm with canonical GameplaySyscallIds!
	engine::ecs::Registry world;
	const engine::ecs::Entity e = world.create();
	require( world.bind( 77u, e ), "bind entity 77" );
	require( world.attach( e, test_ecs::HealthComponent{ 100.0f, 100.0f } ), "attach Health" );
	ReflectedEcsBridge ecsBridge( world );
	ecsBridge.bindReflectedComponent<test_ecs::HealthComponent>();
	const ScriptHostBridge host = ecsBridge.asHostBridge();

	struct StandaloneHostCtx {
		const ScriptHostBridge* host = nullptr;
	} hostCtx{ &host };

	ScriptingVmConfig vmCfg{};
	vmCfg.linearMemoryBytes = mod.vmRequiredMemoryBytes;
	vmCfg.defaultGasLimit = 100000ull;
	SandboxedScriptVm vm( vmCfg, vmCapBits( VmCapability::AllGameplay ) );

	vm.registerSyscall( VmSyscallBinding{
		gameplaySyscallId( GameplaySyscallId::EcsGet ), vmCapBits( VmCapability::ReadWorldQuery ),
		[]( VmSyscallContext& c, void* ud ) noexcept -> VmStatus {
			auto* h = static_cast<StandaloneHostCtx*>( ud )->host;
			const uint32_t off1 = static_cast<uint32_t>( c.regs[1] >> 32u );
			const uint32_t len1 = static_cast<uint32_t>( c.regs[1] & 0xFFFFFFFFull );
			const uint32_t off2 = static_cast<uint32_t>( c.regs[2] >> 32u );
			const uint32_t len2 = static_cast<uint32_t>( c.regs[2] & 0xFFFFFFFFull );
			const std::string_view comp( reinterpret_cast<const char*>( c.linearMemory.data() + off1 ), len1 );
			const std::string_view fld =
				len2 ? std::string_view( reinterpret_cast<const char*>( c.linearMemory.data() + off2 ), len2 )
					 : std::string_view{};
			double v = 0.0;
			const auto st = h->ecsGetChecked( h->userData, c.getI64( 0u ), comp, fld, v );
			if ( st == EcsAccessStatus::Ok ) {
				c.setF64( 0u, v );
				return VmStatus::Ready;
			}
			return st == EcsAccessStatus::MissingEntity ? VmStatus::MissingEntity : VmStatus::MissingComponent;
		},
		&hostCtx } );
	vm.registerSyscall( VmSyscallBinding{
		gameplaySyscallId( GameplaySyscallId::EcsSet ), vmCapBits( VmCapability::WriteWorldState ),
		[]( VmSyscallContext& c, void* ud ) noexcept -> VmStatus {
			auto* h = static_cast<StandaloneHostCtx*>( ud )->host;
			const uint32_t off1 = static_cast<uint32_t>( c.regs[1] >> 32u );
			const uint32_t len1 = static_cast<uint32_t>( c.regs[1] & 0xFFFFFFFFull );
			const uint32_t off2 = static_cast<uint32_t>( c.regs[2] >> 32u );
			const uint32_t len2 = static_cast<uint32_t>( c.regs[2] & 0xFFFFFFFFull );
			const std::string_view comp( reinterpret_cast<const char*>( c.linearMemory.data() + off1 ), len1 );
			const std::string_view fld =
				len2 ? std::string_view( reinterpret_cast<const char*>( c.linearMemory.data() + off2 ), len2 )
					 : std::string_view{};
			const auto st = h->ecsSetChecked( h->userData, c.getI64( 0u ), comp, fld, c.getF64( 3u ) );
			if ( st == EcsAccessStatus::Ok ) {
				c.setI64( 0u, 1 );
				return VmStatus::Ready;
			}
			return st == EcsAccessStatus::MissingEntity ? VmStatus::MissingEntity : VmStatus::MissingComponent;
		},
		&hostCtx } );
	vm.registerSyscall( VmSyscallBinding{
		gameplaySyscallId( GameplaySyscallId::EventEmit ), vmCapBits( VmCapability::EmitGameplayEvent ),
		[]( VmSyscallContext& c, void* ud ) noexcept -> VmStatus {
			auto* h = static_cast<StandaloneHostCtx*>( ud )->host;
			const uint32_t off0 = static_cast<uint32_t>( c.regs[0] >> 32u );
			const uint32_t len0 = static_cast<uint32_t>( c.regs[0] & 0xFFFFFFFFull );
			const std::string_view ev( reinterpret_cast<const char*>( c.linearMemory.data() + off0 ), len0 );
			const bool ok = h->emitEvent( h->userData, ev, c.getI64( 1u ), c.getF64( 2u ) );
			c.setI64( 0u, ok ? 1 : 0 );
			return VmStatus::Ready;
		},
		&hostCtx } );

	VmContext ctx{};
	ctx.initCapacity( vmCfg );
	const std::array<std::pair<uint8_t, uint64_t>, 1> initRegs = { { { 0u, 77ull } } };
	const auto step1 = vm.executeInContext( standaloneDecoded.value(), ctx, true, 100000ull, 0u, initRegs );
	require( step1.status == VmStatus::SuspendedWait && nearD( step1.waitSeconds, 0.1, 1e-6 ),
			 "standalone SandboxedScriptVm suspended at wait_sec(0.1)" );

	const auto step2 = vm.resumeContext( standaloneDecoded.value(), ctx, 100000ull );
	// next_hp = 100 - (5 + 6 + 5) = 84.0
	require( step2.status == VmStatus::Halted && nearD( step2.regF64( 0u ), 84.0, 1e-6 ),
			 "standalone SandboxedScriptVm resumed and computed 84.0" );
	require( nearD( world.get<test_ecs::HealthComponent>( e )->hp, 84.0 ),
			 "standalone SandboxedScriptVm updated ECS Health.hp to 84.0" );
	require( ecsBridge.events().size() == 1u && ecsBridge.events()[0].eventName == "combo_done",
			 "standalone SandboxedScriptVm emitted combo_done event" );

	// 8B: Gameplay NodeGraph compiles directly to VmProgram, binary round-trips, and obeys gas metering
	static constexpr std::string_view kVmGraphJson = R"JSON({
  "version": 1,
  "name": "VmGasGraph",
  "domain": "gameplay",
  "inputs": { "go": "bool", "n": "uint" },
  "nodes": [
    { "id": "lp", "op": "for_loop", "args": ["go", "n", 0.0, 1.5], "params": { "max_iterations": 500 } }
  ],
  "outputs": { "sum": "lp" }
})JSON";

	GraphCompiler gc;
	auto gEff = gc.compileEffect( std::string( kVmGraphJson ) );
	auto gRes = gEff.run( engine::fx::Unit{} );
	require( bool( gRes ), "GraphCompiler::compileEffect succeeded" );
	const CompiledGraph& cg = gRes.value();
	require( cg.gameplayVmLayout.valid && !cg.gameplayVmProgram.code.empty(),
			 "Gameplay NodeGraph lowered directly into VmProgram" );

	const auto gBytes = serializeVmProgram( cg.gameplayVmProgram );
	auto gDecoded = deserializeVmProgram( gBytes );
	require( bool( gDecoded ) && gDecoded.value() == cg.gameplayVmProgram,
			 "Gameplay NodeGraph VmProgram binary round-trip" );

	GraphInterpreter interp;
	auto prep = interp.prepareGameplayRuntime( cg );
	require( bool( prep ), "prepareGameplayRuntime for VmGasGraph" );
	GameplayRuntimeInstance inst = std::move( prep ).value();
	inst.setInput( *inst.findInputIndex( "go" ), LiteralValue::makeBool( true ) );
	inst.setInput( *inst.findInputIndex( "n" ), LiteralValue::makeUint( 200u ) );
	const GameplayHostBridge emptyHost{};

	// Tight gas budget MUST trap VmStatus::OutOfGas via stepGameplayEffect!
	auto gasFail = GraphInterpreter::stepGameplayEffect( inst, emptyHost, 40ull ).run( engine::fx::Unit{} );
	require( !gasFail && gasFail.error().vmStatus == VmStatus::OutOfGas && gasFail.error().nodeName == "lp",
			 "Gameplay NodeGraph gas metering halts with OutOfGas on node 'lp'" );

	// Generous gas budget succeeds with exact result 200 * 1.5 = 300.0
	auto gasOk = GraphInterpreter::stepGameplayEffect( inst, emptyHost, 100000ull ).run( engine::fx::Unit{} );
	require( bool( gasOk ) && nearD( inst.output( *inst.findOutputIndex( "sum" ) ).f32, 300.0 ),
			 "Gameplay NodeGraph succeeds on SandboxedScriptVm -> 300.0" );

	std::cout << "[PASS] Suite 8: Unified SandboxedScriptVm Gameplay Lowering & Binary Serialization\n";
}

// ============================================================================
// Suite 9: Explicit ECS Failure (MissingEntity / MissingComponent) & has_component
// ============================================================================

void runSuite9ExplicitEcsErrors() {
	using engine::core::extensibility::VmStatus;

	engine::ecs::Registry world;
	const engine::ecs::Entity partialEnt = world.create();
	require( world.bind( 102u, partialEnt ), "bind entity 102" );
	require( world.attach( partialEnt, test_ecs::HealthComponent{ 85.0f, 100.0f } ),
			 "attach ONLY Health (not Motion) to entity 102" );

	ReflectedEcsBridge ecsBridge( world );
	ecsBridge.bindReflectedComponent<test_ecs::HealthComponent>();
	ecsBridge.bindReflectedComponent<test_ecs::MotionComponent>();
	const ScriptHostBridge host = ecsBridge.asHostBridge();

	static constexpr std::string_view kEcsCheckScript = R"OS(
fn read_hp_unchecked(ent: int) -> float {
    return ecs_get(ent, "Health", "hp");
}

fn read_vx_unchecked(ent: int) -> float {
    return ecs_get(ent, "Motion", "vx");
}

fn read_vx_guarded(ent: int) -> float {
    if has_component(ent, "Motion", "vx") {
        return ecs_get(ent, "Motion", "vx");
    }
    if has_component(ent, "Health") {
        return ecs_get(ent, "Health", "hp");
    }
    return -1.0;
}
)OS";

	OrraScriptCompiler compiler;
	auto compiled = compiler.compile( kEcsCheckScript, "ecs_strict.os" );
	require( compiled.ok, "compile ecs_strict.os: " + formatDiagnostics( compiled.diagnostics ) );

	OrraScriptRuntime rt;
	rt.loadModule( compiled.module, &host );

	// 1. Missing entity -> MUST fail with MissingEntity + exact file:line:col (NEVER silent 0!)
	{
		auto effRes =
			rt.callEffect( "read_hp_unchecked", { ScriptValue::makeInt( 9999 ) }, &host ).run( engine::fx::Unit{} );
		require( !effRes, "ecs_get on missing entity must fail" );
		const ScriptRuntimeError& err = effRes.error();
		require( err.status == RuntimeStatus::MissingEntity, "status == MissingEntity" );
		require( err.file == "ecs_strict.os" && err.line == 3u && err.col > 1u,
				 "exact file:line:col reported for MissingEntity: " + err.format() );
	}

	// 2. Existing entity missing Motion component -> MUST fail with MissingComponent + exact file:line:col!
	{
		auto effRes =
			rt.callEffect( "read_vx_unchecked", { ScriptValue::makeInt( 102 ) }, &host ).run( engine::fx::Unit{} );
		require( !effRes, "ecs_get on missing component must fail" );
		const ScriptRuntimeError& err = effRes.error();
		require( err.status == RuntimeStatus::MissingComponent, "status == MissingComponent" );
		require( err.file == "ecs_strict.os" && err.line == 7u && err.col > 1u,
				 "exact file:line:col reported for MissingComponent: " + err.format() );
	}

	// 3. Explicit has_component(...) succeeds cleanly for all 3 cases (missing ent, missing comp, present comp)
	{
		const auto rMissing = rt.call( "read_vx_guarded", std::array{ ScriptValue::makeInt( 9999 ) }, &host );
		require( rMissing.status == RuntimeStatus::Ok && nearD( rMissing.returnValue.asFloat(), -1.0 ),
				 "has_component safely handles missing entity -> -1.0" );

		const auto rPartial = rt.call( "read_vx_guarded", std::array{ ScriptValue::makeInt( 102 ) }, &host );
		require( rPartial.status == RuntimeStatus::Ok && nearD( rPartial.returnValue.asFloat(), 85.0 ),
				 "has_component detects missing Motion & reads existing Health.hp -> 85.0" );
	}

	// 4. Gameplay NodeGraph explicit MissingEntity / MissingComponent + branch-arm skipping
	static constexpr std::string_view kEcsGraphJson = R"JSON({
  "version": 1,
  "name": "StrictEcsGraph",
  "domain": "gameplay",
  "inputs": { "do_read": "bool", "ent": "uint" },
  "nodes": [
    { "id": "read_vx", "op": "get_component", "args": ["ent"], "params": { "component": "Motion", "field": "vx" } },
    { "id": "gated", "op": "branch", "args": ["do_read", "read_vx", 42.0] }
  ],
  "outputs": { "val": "gated" }
})JSON";

	GraphCompiler gc;
	auto cgRes = gc.compileFromJson( kEcsGraphJson );
	require( bool( cgRes ), "compile StrictEcsGraph" );
	GraphInterpreter interp;
	auto prep = interp.prepareGameplayRuntime( cgRes.value() );
	require( bool( prep ), "prepare StrictEcsGraph" );
	GameplayRuntimeInstance inst = std::move( prep ).value();

	MockGameplayWorld gw;
	const engine::ecs::Entity ge = gw.ecs.create();
	require( gw.ecs.bind( 102u, ge ), "bind 102 in MockGameplayWorld" );
	require( gw.ecs.attach( ge, test_ecs::HealthComponent{ 85.0f, 100.0f } ), "attach ONLY Health" );
	const GameplayHostBridge gBridge = gw.asGameplayBridge();

	const uint32_t inDoRead = *inst.findInputIndex( "do_read" );
	const uint32_t inEnt = *inst.findInputIndex( "ent" );
	const uint32_t outVal = *inst.findOutputIndex( "val" );

	// Inactive branch arm containing missing-entity get_component MUST NOT fault!
	inst.setInput( inDoRead, LiteralValue::makeBool( false ) );
	inst.setInput( inEnt, LiteralValue::makeUint( 9999u ) );
	auto okSkip = GraphInterpreter::stepGameplayChecked( inst, gBridge );
	require( bool( okSkip ) && nearD( inst.output( outVal ).f32, 42.0 ),
			 "inactive branch arm skips get_component cleanly -> 42.0" );

	// Active branch arm on missing entity -> MUST fail with MissingEntity on node 'read_vx'
	inst.setInput( inDoRead, LiteralValue::makeBool( true ) );
	inst.setInput( inEnt, LiteralValue::makeUint( 9999u ) );
	auto missEnt = GraphInterpreter::stepGameplayChecked( inst, gBridge );
	require( !missEnt && missEnt.error().vmStatus == VmStatus::MissingEntity && missEnt.error().nodeName == "read_vx",
			 "Gameplay NodeGraph get_component fails with MissingEntity on 'read_vx'" );

	// Active branch arm on live entity missing Motion -> MUST fail with MissingComponent on node 'read_vx'
	inst.setInput( inEnt, LiteralValue::makeUint( 102u ) );
	auto missComp = GraphInterpreter::stepGameplayChecked( inst, gBridge );
	require( !missComp && missComp.error().vmStatus == VmStatus::MissingComponent &&
				 missComp.error().nodeName == "read_vx",
			 "Gameplay NodeGraph get_component fails with MissingComponent on 'read_vx'" );

	std::cout << "[PASS] Suite 9: Explicit ECS Failure (MissingEntity / MissingComponent) & has_component\n";
}

// ============================================================================
// Suite 10: Atomic Hot-Reload & Initializer Rollback
// ============================================================================

void runSuite10AtomicHotReloadRollback() {
	OrraScriptCompiler compiler;

	static constexpr std::string_view kGoodV1 = R"OS(
export let mut score: float = 10.0;
export let mut anchor: Vec3 = Vec3 { x: 2.0, y: 3.0, z: 4.0 };

fn add_score(d: float) -> float {
    score += d;
    anchor.x += d;
    return score;
}

fn live_coro() -> float {
    yield 100.0;
    return score + anchor.x;
}
)OS";

	static constexpr std::string_view kBadCompile = R"OS(
export let mut score: float = true;
fn broken( -> int { return; }
)OS";

	static constexpr std::string_view kBadInitDivZero = R"OS(
export let mut score: float = 0.0;
export let mut anchor: Vec3 = Vec3 { x: 0.0, y: 0.0, z: 0.0 };
let mut boom: int = 42 / 0;

fn add_score(d: float) -> float {
    return score + d;
}
)OS";

	static constexpr std::string_view kBadInitMissingEcs = R"OS(
export let mut score: float = 0.0;
let mut missing_hp: float = ecs_get(9999, "Health", "hp");

fn add_score(d: float) -> float {
    return score + d;
}
)OS";

	static constexpr std::string_view kGoodV2 = R"OS(
export let mut score: float = 0.0;
export let mut anchor: Vec3 = Vec3 { x: 0.0, y: 0.0, z: 0.0 };

fn add_score(d: float) -> float {
    score += d * 3.0;
    return score + anchor.x;
}
)OS";

	engine::ecs::Registry world;
	ReflectedEcsBridge ecsBridge( world );
	ecsBridge.bindReflectedComponent<test_ecs::HealthComponent>();
	const ScriptHostBridge host = ecsBridge.asHostBridge();

	auto c1 = compiler.compile( kGoodV1, "atomic_v1.os" );
	require( c1.ok, "compile atomic_v1.os" );

	OrraScriptRuntime rt;
	rt.reserveCoroutines( 2u );
	auto loadRes = rt.loadModuleChecked( c1.module, &host );
	require( bool( loadRes ), "loadModuleChecked V1" );

	// Mutate live state: score = 42.0, anchor.x = 34.0, and park an active coroutine at yield
	const auto s1 = rt.call( "add_score", std::array{ ScriptValue::makeFloat( 32.0 ) }, &host );
	require( s1.status == RuntimeStatus::Ok && nearD( s1.returnValue.asFloat(), 42.0 ), "V1 score == 42.0" );

	const auto coroStart = rt.startCoroutine( "live_coro", {}, &host );
	require( coroStart.status == RuntimeStatus::SuspendedYield && nearD( coroStart.returnValue.asFloat(), 100.0 ),
			 "live_coro suspended at yield 100.0" );
	const uint32_t cid = coroStart.coroutineId;

	// Failure 1: Compile error during hot-reload -> atomic rollback, active state & coroutine untouched!
	{
		auto eff = rt.hotReloadEffect( compiler, std::string( kBadCompile ), "bad_compile.os", &host );
		auto res = eff.run( engine::fx::Unit{} );
		require( !res && res.error().rolledBack && !res.error().compileDiagnostics.empty(),
				 "hotReloadEffect failed with rolledBack=true on compile error" );
		require( rt.isCoroutineActive( cid ), "active coroutine preserved across failed compile hot-reload" );
		const auto gScore = rt.getGlobal( "score" );
		require( gScore.has_value() && nearD( gScore->asFloat(), 42.0 ), "live global score untouched (42.0)" );
	}

	// Failure 2: Valid syntax, DivisionByZero in initializer -> atomic rollback, active state & coroutine untouched!
	{
		auto eff = rt.hotReloadEffect( compiler, std::string( kBadInitDivZero ), "bad_init_div0.os", &host );
		auto res = eff.run( engine::fx::Unit{} );
		require( !res && res.error().rolledBack && res.error().status == RuntimeStatus::DivisionByZero,
				 "hotReloadEffect rolled back on initializer DivisionByZero" );
		require( res.error().runtimeError.file == "bad_init_div0.os" && res.error().runtimeError.line == 4u,
				 "structured file:line:col reported for initializer DivisionByZero" );
		require( rt.isCoroutineActive( cid ), "active coroutine preserved across failed div0 initializer" );
		const auto gScore = rt.getGlobal( "score" );
		require( gScore.has_value() && nearD( gScore->asFloat(), 42.0 ), "live global score still 42.0" );
	}

	// Failure 3: Valid syntax, MissingEntity in initializer -> atomic rollback, active state & coroutine untouched!
	{
		auto sum = rt.hotReloadFromSource( compiler, kBadInitMissingEcs, "bad_init_ecs.os", &host );
		require( !sum.ok && sum.rolledBack && sum.failureStatus == RuntimeStatus::MissingEntity,
				 "hotReloadFromSource rolled back on initializer MissingEntity" );
		require( sum.runtimeError.file == "bad_init_ecs.os" && sum.runtimeError.line == 3u,
				 "structured file:line:col reported for initializer MissingEntity" );
		require( rt.isCoroutineActive( cid ), "active coroutine preserved across failed ECS initializer" );

		// Resume the active V1 coroutine — proves V1 bytecode, state, and coroutine survived ALL 3 failed reloads!
		const auto coroEnd = rt.resumeCoroutine( cid, 0.0, &host );
		require( coroEnd.status == RuntimeStatus::Ok && nearD( coroEnd.returnValue.asFloat(), 76.0 ),
				 "V1 coroutine completed cleanly with preserved globals (42.0 + 34.0 == 76.0)" );
	}

	// Valid V2 hot-reload -> commits atomically preserving live globals!
	{
		auto eff = rt.hotReloadEffect( compiler, std::string( kGoodV2 ), "atomic_v2.os", &host );
		auto res = eff.run( engine::fx::Unit{} );
		require( bool( res ) && res.value().ok && !res.value().rolledBack && res.value().preservedGlobals == 2u,
				 "valid V2 hotReloadEffect committed atomically preserving 2 globals" );
		// score = 42 + 10*3 = 72, anchor.x = 34 => returns 106.0
		const auto s2 = rt.call( "add_score", std::array{ ScriptValue::makeFloat( 10.0 ) }, &host );
		require( s2.status == RuntimeStatus::Ok && nearD( s2.returnValue.asFloat(), 106.0 ),
				 "V2 logic operates on preserved state -> 106.0" );
	}

	std::cout << "[PASS] Suite 10: Atomic Hot-Reload & Initializer Rollback (Compile & Runtime Faults)\n";
}

// ============================================================================
// Suite 11: Multi-Rate Residual-dt Sync (30/60/120/144/240 Hz) &
//           Event-/Effect-Driven SystemScheduler + EventBus Zero-Polling Proof
// ============================================================================

void runSuite11MultiRateResidualAndEventDrivenScheduler() {
	using namespace engine::events;
	using namespace engine::tick;

	// 11A: 10 consecutive wait_sec(0.05) = 0.500s across 30, 60, 120, 144, 240 Hz!
	//      Without residual-dt preservation, 30 Hz drifts +33% (0.667s) and 144 Hz drifts +11% (0.556s)!
	//      With exact residual-dt carry, ALL FIVE rates finish on the exact tick reaching 500,000,000 ns!
	static constexpr std::string_view kPulseCoroScript = R"OS(
fn ten_pulses() -> int {
    let mut done: int = 0;
    for i in 0..10 {
        wait_sec(0.05);
        done += 1;
    }
    return done;
}
)OS";

	OrraScriptCompiler scriptCompiler;
	auto coroMod = scriptCompiler.compile( kPulseCoroScript, "residual_coro.os" );
	require( coroMod.ok, "compile residual_coro.os" );

	static constexpr std::array<uint32_t, 5> kRatesHz = { 30u, 60u, 120u, 144u, 240u };
	for ( const uint32_t hz : kRatesHz ) {
		const TickRate rate = TickRate::hz( hz );
		OrraScriptRuntime rt;
		rt.reserveCoroutines( 2u );
		rt.loadModule( coroMod.module );

		auto r = rt.startCoroutineAt( "ten_pulses", 0ull );
		require( r.status == RuntimeStatus::SuspendedWait, "coro suspended on first wait_sec(0.05)" );
		const uint32_t cid = r.coroutineId;

		SimTimeNs prevNs = 0ull;
		SimTimeNs finishedAtNs = 0ull;
		for ( uint64_t tick = 1ull; tick <= static_cast<uint64_t>( hz ) * 2ull; ++tick ) {
			const SimTimeNs curNs = rate.timeForTick( tick );
			const int64_t dtNs = static_cast<int64_t>( curNs - prevNs );
			prevNs = curNs;
			r = rt.resumeCoroutineNs( cid, dtNs, curNs );
			if ( r.status == RuntimeStatus::Ok ) {
				finishedAtNs = curNs;
				break;
			}
		}
		require( r.status == RuntimeStatus::Ok && r.returnValue.asInt() == 10,
				 "ten_pulses completed all 10 waits at " + std::to_string( hz ) + " Hz" );
		// Every rate 30/60/120/144/240 Hz divides 0.5s evenly: 15, 30, 60, 72, 120 ticks => EXACT 500,000,000 ns!
		require( finishedAtNs == 500'000'000ull,
				 "zero-drift exact 500,000,000 ns completion at " + std::to_string( hz ) + " Hz, got " +
					 std::to_string( finishedAtNs ) );
	}

	// 11B: 10 consecutive Gameplay NodeGraph Delay(0.05s) pulses across 30, 60, 120, 144, 240 Hz!
	static constexpr std::string_view kPulseDelayGraph = R"JSON({
  "version": 1,
  "name": "ResidualDelayGraph",
  "domain": "gameplay",
  "inputs": { "trig": "bool", "dt": "float" },
  "nodes": [
    { "id": "d", "op": "delay", "args": ["trig", 0.05, "dt"] }
  ],
  "outputs": { "pulse": "d" }
})JSON";

	GraphCompiler gc;
	auto dgRes = gc.compileFromJson( kPulseDelayGraph );
	require( bool( dgRes ), "compile ResidualDelayGraph" );
	GraphInterpreter interp;
	const GameplayHostBridge emptyHost{};

	for ( const uint32_t hz : kRatesHz ) {
		const TickRate rate = TickRate::hz( hz );
		auto prep = interp.prepareGameplayRuntime( dgRes.value() );
		require( bool( prep ), "prepare ResidualDelayGraph" );
		GameplayRuntimeInstance inst = std::move( prep ).value();
		const uint32_t inTrig = *inst.findInputIndex( "trig" );
		const uint32_t inDt = *inst.findInputIndex( "dt" );
		const uint32_t outPulse = *inst.findOutputIndex( "pulse" );
		inst.setInput( inTrig, LiteralValue::makeBool( true ) );

		SimTimeNs prevNs = 0ull;
		uint32_t pulseCount = 0u;
		SimTimeNs tenthPulseNs = 0ull;
		for ( uint64_t tick = 1ull; tick <= static_cast<uint64_t>( hz ) * 2ull; ++tick ) {
			const SimTimeNs curNs = rate.timeForTick( tick );
			const double dtSec = static_cast<double>( curNs - prevNs ) * 1e-9;
			prevNs = curNs;
			inst.setInputF64( inDt, dtSec );
			GraphInterpreter::stepGameplay( inst, emptyHost );
			if ( inst.output( outPulse ).b ) {
				++pulseCount;
				if ( pulseCount == 10u ) {
					tenthPulseNs = curNs;
					break;
				}
			}
		}
		require( pulseCount == 10u && tenthPulseNs == 500'000'000ull,
				 "Gameplay Delay zero-drift exact 500,000,000 ns at " + std::to_string( hz ) + " Hz, got " +
					 std::to_string( tenthPulseNs ) + " ns (pulses=" + std::to_string( pulseCount ) + ")" );
	}

	// 11C: Event- & Effect-Driven SystemScheduler + EventBus Interop (ZERO idle polling, ZERO steady-state alloc!)
	static constexpr std::string_view kEventScript = R"OS(
export let mut completed_alerts: int = 0;

fn on_alert(ent: int, amount: float) -> float {
    emit_event("arm_trap", ent, amount);
    wait_sec(0.5);
    let hp = ecs_get(ent, "Health", "hp");
    let next_hp = clamp(hp - amount, 0.0, 100.0);
    ecs_set(ent, "Health", "hp", next_hp);
    completed_alerts += 1;
    return next_hp;
}
)OS";

	static constexpr std::string_view kEventGraphJson = R"JSON({
  "version": 1,
  "name": "EventDrivenTrapGraph",
  "domain": "gameplay",
  "inputs": {
    "trigger": "bool",
    "entity_id": "uint",
    "payload": "float",
    "dt": "float"
  },
  "nodes": [
    { "id": "arm", "op": "delay", "args": ["trigger", 0.25, "dt"] },
    { "id": "imp_vec", "op": "vec3", "args": [0.0, "payload", 0.0] },
    { "id": "push", "op": "apply_impulse", "args": ["arm", "entity_id", "imp_vec"] },
    { "id": "done_ev", "op": "emit_event", "args": ["arm", "entity_id", "payload"], "params": { "event": "trap_completed" } }
  ],
  "outputs": {
    "pushed": "push",
    "emitted": "done_ev"
  }
})JSON";

	auto evScriptComp = scriptCompiler.compile( kEventScript, "event_sched.os" );
	require( evScriptComp.ok, "compile event_sched.os: " + formatDiagnostics( evScriptComp.diagnostics ) );

	auto evGraphComp = gc.compileFromJson( kEventGraphJson );
	require( bool( evGraphComp ), "compile EventDrivenTrapGraph" );

	MockGameplayWorld world;
	const engine::ecs::Entity hero = world.ecs.create();
	require( world.ecs.bind( 101u, hero ), "bind entity 101" );
	require( world.ecs.attach( hero, test_ecs::HealthComponent{ 100.0f, 100.0f } ), "attach Health 100" );

	OrraScriptRuntime scriptRt;
	scriptRt.reserveCoroutines( 4u );
	const ScriptHostBridge scriptHost = world.ecsBridge.asHostBridge();
	scriptRt.loadModule( evScriptComp.module, &scriptHost );

	auto prepGraph = interp.prepareGameplayRuntime( evGraphComp.value() );
	require( bool( prepGraph ), "prepare EventDrivenTrapGraph" );
	GameplayRuntimeInstance graphInst = std::move( prepGraph ).value();

	EventBus bus;
	bus.registerEvent<ScriptSignalEvent>();
	SystemScheduler scheduler( bus, false );

	OrraScriptSystem scriptSys( scriptRt, scriptHost );
	require( scriptSys.bindEventHandler( "alert_start", "on_alert", true ), "bind alert_start -> on_alert coroutine" );
	DomainConfig scriptDomCfg{};
	scriptDomCfg.id = 1u;
	scriptDomCfg.name = "OrraScript";
	scriptDomCfg.priority = 10u;
	scriptDomCfg.writes = mask( Resource::EntityStructure );
	scriptDomCfg.maxCatchUpSteps = 8u;
	scriptSys.registerOn( scheduler, bus, scriptDomCfg );

	GameplayGraphSystem graphSys( graphInst, world.asGameplayBridge() );
	graphSys.setTriggerEventFilter( "arm_trap" );
	require( graphSys.bindTriggerInput( "trigger" ) && graphSys.bindEntityIdInput( "entity_id" ) &&
				 graphSys.bindPayloadInput( "payload" ) && graphSys.bindDtInput( "dt" ),
			 "bind GameplayGraphSystem inputs" );
	DomainConfig graphDomCfg{};
	graphDomCfg.id = 2u;
	graphDomCfg.name = "GameplayGraph";
	graphDomCfg.priority = 20u;
	graphDomCfg.reads = mask( Resource::EntityStructure );
	graphDomCfg.writes = mask( Resource::EntityStructure );
	graphDomCfg.maxCatchUpSteps = 8u;
	graphSys.registerOn( scheduler, bus, graphDomCfg );

	auto trapDoneCursor = bus.subscribe<ScriptSignalEvent>();

	// Phase 1: Advance 10 full seconds while idle -> ZERO polling ticks executed!
	(void)scheduler.advanceBySeconds( 10.0 );
	require( scriptSys.ticksExecuted() == 0ull && graphSys.ticksExecuted() == 0ull,
			 "ZERO polling ticks while idle over 10 seconds" );

	// Phase 2: Publish "alert_start" at t = 10.0 s and advance 1.0 s under ScopedZeroAllocGuard!
	//          Expected exact causal timeline:
	//            t = 10.00 s: OrraScriptSystem wakes -> emits "arm_trap", sleeps until 10.50 s
	//            t = 10.00 s: GameplayGraphSystem wakes -> arms Delay(0.25s), sleeps until 10.25 s
	//            t = 10.25 s: GameplayGraphSystem wakes at exact deadline -> apply_impulse(0, 25, 0) + emits "trap_completed", returns to sleep
	//            t = 10.50 s: OrraScriptSystem wakes at exact deadline -> Health.hp = 75, completed_alerts = 1, returns to sleep
	{
		auto pub = bus.tryPublish<ScriptSignalEvent>( scheduler.nowNs(), kGlobalDomain,
													  ScriptSignalEvent::make( "alert_start", 101, 25.0 ) );
		require( bool( pub ), "publish alert_start" );
	}

	uint64_t schedAllocs = 0ull;
	AdvanceSummary advSummary{};
	{
		ScopedZeroAllocGuard guard;
		advSummary = scheduler.advanceBySeconds( 1.0 );
		schedAllocs = guard.finishAndReadCount();
	}

	require( advSummary.effectErrors == 0u,
			 "expected 0 effect errors during Suite 11C advance, got " + std::to_string( advSummary.effectErrors ) );
	require( schedAllocs == 0ull,
			 "expected 0 steady-state heap allocations during event- & deadline-driven SystemScheduler advance, got " +
				 std::to_string( schedAllocs ) );
	require( world.impulseCalls == 1ull && nearD( world.lastImpulseY, 25.0 ),
			 "GameplayGraphSystem fired impulse after exact 0.25s deadline" );
	require( nearD( world.ecs.get<test_ecs::HealthComponent>( hero )->hp, 75.0 ),
			 "OrraScriptSystem resumed coroutine after exact 0.50s deadline -> hp == 75.0" );
	require( scriptRt.getGlobal( "completed_alerts" )->asInt() == 1, "completed_alerts == 1" );
	require( scriptRt.activeCoroutineCount() == 0u, "all coroutines completed" );

	// Verify causal EventBus timestamps on "arm_trap" (10.00s) and "trap_completed" (10.25s)
	bool sawArmTrapAt10s = false;
	bool sawTrapCompletedAt10_25s = false;
	auto drainedSignals = bus.tryDrain<ScriptSignalEvent>( trapDoneCursor );
	require( bool( drainedSignals ), "drain EventBus signals" );
	for ( size_t i = 0u; i < drainedSignals.value().size(); ++i ) {
		const auto& env = drainedSignals.value()[i];
		if ( env.payload.eventName() == "arm_trap" && env.simTimeNs == 10'000'000'000ull ) {
			sawArmTrapAt10s = true;
		}
		if ( env.payload.eventName() == "trap_completed" && env.simTimeNs == 10'250'000'000ull ) {
			sawTrapCompletedAt10_25s = true;
		}
	}
	require( sawArmTrapAt10s, "OrraScript emitted 'arm_trap' onto EventBus at exact t=10.00s" );
	require( sawTrapCompletedAt10_25s, "GameplayGraph emitted 'trap_completed' onto EventBus at exact t=10.25s" );

	const uint64_t scriptTicksAfter = scriptSys.ticksExecuted();
	const uint64_t graphTicksAfter = graphSys.ticksExecuted();
	require( scriptTicksAfter <= 4ull && graphTicksAfter <= 4ull,
			 "event/deadline wakeup ran minimal exact ticks (not 60/120 Hz polling!)" );
	require( scheduler.isAsleep( 1u ) && scheduler.isAsleep( 2u ),
			 "both script and gameplay graph domains returned to sleep when idle" );

	// Phase 3: Advance another 10 full seconds while idle -> ZERO additional ticks!
	(void)scheduler.advanceBySeconds( 10.0 );
	require( scriptSys.ticksExecuted() == scriptTicksAfter && graphSys.ticksExecuted() == graphTicksAfter,
			 "ZERO additional polling ticks over next 10 idle seconds" );

	std::cout << "[PASS] Suite 11: Multi-Rate Residual-dt (30/60/120/144/240 Hz) & Event-Driven SystemScheduler\n";
}

// ============================================================================
// Suite 12: Integration Regressions — Event Tail Preservation on Fault,
//           64-bit Entity ID Range Validation & Atomic System Hot-Reload Rebind
// ============================================================================

void runSuite12EventTailEntityRangeAndAtomicRebind() {
	using namespace engine::events;
	using namespace engine::tick;
	using engine::core::extensibility::VmStatus;

	// 12A: Middle-event fault MUST preserve the unprocessed event suffix (NO dropped tail, NO double-processing!)
	{
		static constexpr std::string_view kDamageScript = R"OS(
fn on_damage(ent: int, dmg: float) -> float {
    let hp = ecs_get(ent, "Health", "hp");
    let next_hp = hp - dmg;
    ecs_set(ent, "Health", "hp", next_hp);
    return next_hp;
}
)OS";

		static constexpr std::string_view kDamageGraphJson = R"JSON({
  "version": 1,
  "name": "StrictHitGraph",
  "domain": "gameplay",
  "inputs": {
    "trigger": "bool",
    "entity_id": "uint",
    "payload": "float"
  },
  "nodes": [
    { "id": "cur", "op": "get_component", "args": ["entity_id"], "params": { "component": "Health", "field": "hp" } },
    { "id": "next_hp", "op": "sub", "args": ["cur", "payload"] },
    { "id": "wr", "op": "set_component", "args": ["trigger", "entity_id", "next_hp"], "params": { "component": "Health", "field": "hp" } }
  ],
  "outputs": { "ok": "wr" }
})JSON";

		OrraScriptCompiler compiler;
		auto sc = compiler.compile( kDamageScript, "tail_test.os" );
		require( sc.ok, "compile tail_test.os" );

		GraphCompiler gc;
		auto gcRes = gc.compileFromJson( kDamageGraphJson );
		require( bool( gcRes ), "compile StrictHitGraph" );
		GraphInterpreter interp;
		auto prep = interp.prepareGameplayRuntime( gcRes.value() );
		require( bool( prep ), "prepare StrictHitGraph" );
		GameplayRuntimeInstance gInst = std::move( prep ).value();

		MockGameplayWorld world;
		const engine::ecs::Entity e10 = world.ecs.create();
		const engine::ecs::Entity e20 = world.ecs.create();
		require( world.ecs.bind( 10u, e10 ) && world.ecs.bind( 20u, e20 ), "bind entities 10 and 20" );
		require( world.ecs.attach( e10, test_ecs::HealthComponent{ 100.0f, 100.0f } ), "attach Health 100 to 10" );
		require( world.ecs.attach( e20, test_ecs::HealthComponent{ 100.0f, 100.0f } ), "attach Health 100 to 20" );

		OrraScriptRuntime scriptRt;
		const ScriptHostBridge scriptHost = world.ecsBridge.asHostBridge();
		scriptRt.loadModule( sc.module, &scriptHost );

		EventBus bus;
		bus.registerEvent<ScriptSignalEvent>();
		SystemScheduler scheduler( bus, false );

		OrraScriptSystem scriptSys( scriptRt, scriptHost );
		require( scriptSys.bindEventHandler( "dmg_script", "on_damage", false ), "bind dmg_script" );
		DomainConfig sCfg{};
		sCfg.id = 1u;
		sCfg.name = "ScriptTail";
		sCfg.writes = mask( Resource::EntityStructure );
		scriptSys.registerOn( scheduler, bus, sCfg );

		GameplayGraphSystem graphSys( gInst, world.asGameplayBridge() );
		graphSys.setTriggerEventFilter( "dmg_graph" );
		require( graphSys.bindTriggerInput( "trigger" ) && graphSys.bindEntityIdInput( "entity_id" ) &&
					 graphSys.bindPayloadInput( "payload" ),
				 "bind graph tail inputs" );
		DomainConfig gCfg{};
		gCfg.id = 2u;
		gCfg.name = "GraphTail";
		gCfg.writes = mask( Resource::EntityStructure );
		graphSys.registerOn( scheduler, bus, gCfg );

		// Publish 3 script events in ONE batch: [valid(10,-15), fault(999,-10), valid(20,-25)]
		require( bool( bus.tryPublish<ScriptSignalEvent>( 0ull, kGlobalDomain,
														  ScriptSignalEvent::make( "dmg_script", 10, 15.0 ), {}, 0u ) ),
				 "publish script ev[0]" );
		require( bool( bus.tryPublish<ScriptSignalEvent>( 0ull, kGlobalDomain,
														  ScriptSignalEvent::make( "dmg_script", 999, 10.0 ), {},
														  1u ) ),
				 "publish script ev[1]" );
		require( bool( bus.tryPublish<ScriptSignalEvent>( 0ull, kGlobalDomain,
														  ScriptSignalEvent::make( "dmg_script", 20, 25.0 ), {}, 2u ) ),
				 "publish script ev[2]" );

		const auto s1 = scheduler.advanceBy( 1000ull );
		require( s1.effectErrors == 1u, "OrraScriptSystem reported exactly 1 middle-event error" );
		require( scriptSys.quarantinedEventCount() == 1ull && scriptSys.lastFaultedSignal().valid &&
					 scriptSys.lastFaultedSignal().entityId == 999 &&
					 scriptSys.lastFaultedSignal().statusCode == static_cast<uint32_t>( RuntimeStatus::MissingEntity ),
				 "OrraScriptSystem quarantined middle fault (entity 999, MissingEntity)" );
		require( scriptSys.pendingEventCount( bus ) == 1u,
				 "OrraScriptSystem preserved unprocessed tail event in EventBus (pending == 1)" );
		require( nearD( world.ecs.get<test_ecs::HealthComponent>( e10 )->hp, 85.0 ) &&
					 nearD( world.ecs.get<test_ecs::HealthComponent>( e20 )->hp, 100.0 ),
				 "ev[0] applied to e10 (85.0) while tail ev[2] for e20 awaits resume (100.0)" );

		// Resume domain -> tail ev[2] MUST run cleanly without double-processing ev[0] or re-faulting ev[1]!
		scheduler.wake( 1u, scheduler.nowNs() );
		const auto s2 = scheduler.advanceBy( 0ull );
		require( s2.effectErrors == 0u, "resume tick processed tail with 0 errors" );
		require( scriptSys.pendingEventCount( bus ) == 0u && scriptSys.quarantinedEventCount() == 1ull,
				 "tail fully drained and ev[1] was not retried" );
		require( nearD( world.ecs.get<test_ecs::HealthComponent>( e10 )->hp, 85.0 ) &&
					 nearD( world.ecs.get<test_ecs::HealthComponent>( e20 )->hp, 75.0 ),
				 "e10 stayed 85.0 (no double-processing) and e20 updated to 75.0 (tail preserved!)" );

		// Same middle-event tail-preservation proof for GameplayGraphSystem: [valid(10,-5), fault(999,-5), valid(20,-10)]
		require( bool( bus.tryPublish<ScriptSignalEvent>( scheduler.nowNs(), kGlobalDomain,
														  ScriptSignalEvent::make( "dmg_graph", 10, 5.0 ), {}, 0u ) ),
				 "publish graph ev[0]" );
		require( bool( bus.tryPublish<ScriptSignalEvent>( scheduler.nowNs(), kGlobalDomain,
														  ScriptSignalEvent::make( "dmg_graph", 999, 5.0 ), {}, 1u ) ),
				 "publish graph ev[1]" );
		require( bool( bus.tryPublish<ScriptSignalEvent>( scheduler.nowNs(), kGlobalDomain,
														  ScriptSignalEvent::make( "dmg_graph", 20, 10.0 ), {}, 2u ) ),
				 "publish graph ev[2]" );

		const auto g1 = scheduler.advanceBy( 1000ull );
		require( g1.effectErrors == 1u, "GameplayGraphSystem reported exactly 1 middle-event error" );
		require( graphSys.quarantinedEventCount() == 1ull && graphSys.lastFaultedSignal().valid &&
					 graphSys.lastFaultedSignal().entityId == 999 &&
					 graphSys.lastFaultedSignal().statusCode == static_cast<uint32_t>( VmStatus::MissingEntity ),
				 "GameplayGraphSystem quarantined middle fault (entity 999, MissingEntity)" );
		require( graphSys.pendingEventCount( bus ) == 1u,
				 "GameplayGraphSystem preserved unprocessed tail event in EventBus (pending == 1)" );
		require( nearD( world.ecs.get<test_ecs::HealthComponent>( e10 )->hp, 80.0 ) &&
					 nearD( world.ecs.get<test_ecs::HealthComponent>( e20 )->hp, 75.0 ),
				 "graph ev[0] applied to e10 (80.0) while tail ev[2] for e20 awaits resume (75.0)" );

		scheduler.wake( 2u, scheduler.nowNs() );
		const auto g2 = scheduler.advanceBy( 0ull );
		require( g2.effectErrors == 0u && graphSys.pendingEventCount( bus ) == 0u &&
					 graphSys.quarantinedEventCount() == 1ull,
				 "GameplayGraphSystem resume processed tail cleanly with 0 errors" );
		require( nearD( world.ecs.get<test_ecs::HealthComponent>( e10 )->hp, 80.0 ) &&
					 nearD( world.ecs.get<test_ecs::HealthComponent>( e20 )->hp, 65.0 ),
				 "graph e10 stayed 80.0 (no double-processing) and e20 updated to 65.0 (tail preserved!)" );
	}

	// 12B: 64-bit entity ID range validation (4,294,967,297 = (1<<32)+1 MUST NEVER truncate/alias entity 1!)
	{
		static constexpr int64_t kTruncatingAliasId = 4'294'967'297LL; // (1LL << 32) + 1 -> uint32_t(1) if truncated!
		MockGameplayWorld world;
		const engine::ecs::Entity ent1 = world.ecs.create();
		require( world.ecs.bind( 1u, ent1 ), "bind live entity 1" );
		require( world.ecs.attach( ent1, test_ecs::HealthComponent{ 100.0f, 100.0f } ), "attach Health 100 to 1" );
		const ScriptHostBridge host = world.ecsBridge.asHostBridge();

		static constexpr std::string_view kIdRangeScript = R"OS(
fn get_hp(ent: int) -> float {
    return ecs_get(ent, "Health", "hp");
}
fn set_hp(ent: int, v: float) -> bool {
    return ecs_set(ent, "Health", "hp", v);
}
fn check_has(ent: int) -> bool {
    return has_component(ent, "Health", "hp");
}
)OS";

		OrraScriptCompiler compiler;
		auto sc = compiler.compile( kIdRangeScript, "entity_range.os" );
		require( sc.ok, "compile entity_range.os" );
		OrraScriptRuntime rt;
		rt.loadModule( sc.module, &host );

		// Positive control: entity 1 exists
		const auto okHas = rt.call( "check_has", std::array{ ScriptValue::makeInt( 1 ) }, &host );
		require( okHas.status == RuntimeStatus::Ok && okHas.returnValue.asBool(), "has_component(1) == true" );

		// Out-of-range 64-bit alias 4,294,967,297 MUST fail explicitly and NEVER touch entity 1!
		const auto badHas = rt.call( "check_has", std::array{ ScriptValue::makeInt( kTruncatingAliasId ) }, &host );
		require( badHas.status == RuntimeStatus::Ok && !badHas.returnValue.asBool(),
				 "has_component(4294967297) == false (never aliases entity 1!)" );

		const auto badGet = rt.call( "get_hp", std::array{ ScriptValue::makeInt( kTruncatingAliasId ) }, &host );
		require( badGet.status == RuntimeStatus::InvalidEntityId,
				 "ecs_get(4294967297) fails with InvalidEntityId" );

		const auto badNegGet = rt.call( "get_hp", std::array{ ScriptValue::makeInt( -1 ) }, &host );
		require( badNegGet.status == RuntimeStatus::InvalidEntityId, "ecs_get(-1) fails with InvalidEntityId" );

		const auto badSet =
			rt.call( "set_hp", std::array{ ScriptValue::makeInt( kTruncatingAliasId ), ScriptValue::makeFloat( 1.0 ) },
					 &host );
		require( badSet.status == RuntimeStatus::InvalidEntityId,
				 "ecs_set(4294967297) fails with InvalidEntityId" );
		require( nearD( world.ecs.get<test_ecs::HealthComponent>( ent1 )->hp, 100.0 ),
				 "live entity 1 Health.hp remains untouched at 100.0!" );

		// GameplayGraphSystem receiving EventBus signal with entityId = 4,294,967,297 MUST reject with InvalidEntityId
		// and preserve subsequent valid event targeting entity 1!
		static constexpr std::string_view kGraphJson = R"JSON({
  "version": 1,
  "name": "RangeCheckGraph",
  "domain": "gameplay",
  "inputs": { "trigger": "bool", "entity_id": "uint", "payload": "float" },
  "nodes": [
    { "id": "cur", "op": "get_component", "args": ["entity_id"], "params": { "component": "Health", "field": "hp" } },
    { "id": "nxt", "op": "sub", "args": ["cur", "payload"] },
    { "id": "wr", "op": "set_component", "args": ["trigger", "entity_id", "nxt"], "params": { "component": "Health", "field": "hp" } }
  ],
  "outputs": { "ok": "wr" }
})JSON";

		GraphCompiler gc;
		auto cg = gc.compileFromJson( kGraphJson );
		require( bool( cg ), "compile RangeCheckGraph" );
		GraphInterpreter interp;
		auto prep = interp.prepareGameplayRuntime( cg.value() );
		require( bool( prep ), "prepare RangeCheckGraph" );
		GameplayRuntimeInstance gInst = std::move( prep ).value();

		EventBus bus;
		bus.registerEvent<ScriptSignalEvent>();
		SystemScheduler scheduler( bus, false );

		GameplayGraphSystem graphSys( gInst, world.asGameplayBridge() );
		graphSys.setTriggerEventFilter( "hit" );
		require( graphSys.bindTriggerInput( "trigger" ) && graphSys.bindEntityIdInput( "entity_id" ) &&
					 graphSys.bindPayloadInput( "payload" ),
				 "bind RangeCheckGraph inputs" );
		DomainConfig gCfg{};
		gCfg.id = 2u;
		gCfg.name = "RangeCheck";
		graphSys.registerOn( scheduler, bus, gCfg );

		require( bool( bus.tryPublish<ScriptSignalEvent>( 0ull, kGlobalDomain,
														  ScriptSignalEvent::make( "hit", kTruncatingAliasId, 50.0 ),
														  {}, 0u ) ),
				 "publish out-of-range alias event" );
		require( bool( bus.tryPublish<ScriptSignalEvent>( 0ull, kGlobalDomain,
														  ScriptSignalEvent::make( "hit", 1LL, 10.0 ), {}, 1u ) ),
				 "publish valid trailing event for entity 1" );

		const auto r1 = scheduler.advanceBy( 1000ull );
		require( r1.effectErrors == 1u && graphSys.quarantinedEventCount() == 1ull &&
					 graphSys.lastFaultedSignal().entityId == kTruncatingAliasId &&
					 graphSys.lastFaultedSignal().statusCode == static_cast<uint32_t>( VmStatus::InvalidEntityId ),
				 "GameplayGraphSystem rejected entityId=4294967297 with InvalidEntityId" );
		require( nearD( world.ecs.get<test_ecs::HealthComponent>( ent1 )->hp, 100.0 ),
				 "entity 1 was NOT corrupted by truncated alias 4294967297!" );
		require( graphSys.pendingEventCount( bus ) == 1u, "valid trailing event for entity 1 preserved" );

		scheduler.wake( 2u, scheduler.nowNs() );
		const auto r2 = scheduler.advanceBy( 0ull );
		require( r2.effectErrors == 0u && nearD( world.ecs.get<test_ecs::HealthComponent>( ent1 )->hp, 90.0 ),
				 "trailing valid event updated entity 1 hp to 90.0" );
	}

	// 12C: Atomic OrraScriptSystem hot-reload rejects dropped/signature-changed bound handlers
	//      AND value-captured hotReloadEffect executes safely after temporary compiler/host destruction!
	{
		static constexpr std::string_view kSysV1 = R"OS(
export let mut hits: int = 0;

fn on_ping(ent: int, amount: float) -> float {
    hits += 1;
    return amount;
}
)OS";

		static constexpr std::string_view kSysDroppedHandler = R"OS(
export let mut hits: int = 0;

fn unrelated_fn(ent: int, amount: float) -> float {
    hits += 999;
    return amount;
}
)OS";

		static constexpr std::string_view kSysChangedSig = R"OS(
export let mut hits: int = 0;

fn on_ping(ent: int, amount: float, extra: int) -> float {
    hits += extra;
    return amount;
}
)OS";

		static constexpr std::string_view kSysV2Reordered = R"OS(
export let mut hits: int = 0;

fn helper_first(x: float) -> float {
    return x * 2.0;
}

fn on_ping(ent: int, amount: float) -> float {
    hits += 10;
    return helper_first(amount);
}
)OS";

		engine::ecs::Registry world;
		ReflectedEcsBridge ecsBridge( world );
		const ScriptHostBridge host = ecsBridge.asHostBridge();

		OrraScriptCompiler compiler;
		auto c1 = compiler.compile( kSysV1, "sys_v1.os" );
		require( c1.ok, "compile sys_v1.os" );

		OrraScriptRuntime rt;
		rt.loadModule( c1.module, &host );

		EventBus bus;
		bus.registerEvent<ScriptSignalEvent>();
		SystemScheduler scheduler( bus, false );

		OrraScriptSystem sys( rt, host );
		require( sys.bindEventHandler( "ping", "on_ping", false ), "bind ping -> on_ping" );
		DomainConfig cfg{};
		cfg.id = 1u;
		cfg.name = "AtomicRebind";
		sys.registerOn( scheduler, bus, cfg );

		require( bool( bus.tryPublish<ScriptSignalEvent>( 0ull, kGlobalDomain,
														  ScriptSignalEvent::make( "ping", 1, 5.0 ) ) ),
				 "publish V1 ping" );
		require( scheduler.advanceBy( 1000ull ).effectErrors == 0u && rt.getGlobal( "hits" )->asInt() == 1,
				 "V1 on_ping incremented hits to 1" );

		// Reject reload that drops bound handler `on_ping` (even though unrelated_fn now occupies index 0!)
		{
			const HotReloadSummary dropSum = sys.hotReloadFromSource( compiler, kSysDroppedHandler, "sys_drop.os" );
			require( !dropSum.ok && dropSum.rolledBack && dropSum.failureStatus == RuntimeStatus::FunctionNotFound,
					 "hot-reload dropping bound handler 'on_ping' rejected atomically" );
			require( sys.bindingsValid(), "bindings remain valid after atomic rejection" );
			require( bool( bus.tryPublish<ScriptSignalEvent>( scheduler.nowNs(), kGlobalDomain,
															  ScriptSignalEvent::make( "ping", 1, 5.0 ) ) ),
					 "publish ping after rejected drop reload" );
			require( scheduler.advanceBy( 1000ull ).effectErrors == 0u && rt.getGlobal( "hits" )->asInt() == 2,
					 "prior V1 on_ping still executes cleanly (hits == 2, NOT 1000 from unrelated_fn!)" );
		}

		// Reject reload that changes bound handler `on_ping` signature
		{
			const HotReloadSummary sigSum = sys.hotReloadFromSource( compiler, kSysChangedSig, "sys_sig.os" );
			require( !sigSum.ok && sigSum.rolledBack && sigSum.failureStatus == RuntimeStatus::WrongArgumentCount,
					 "hot-reload changing bound handler signature rejected atomically" );
			require( rt.getGlobal( "hits" )->asInt() == 2, "live global hits preserved at 2" );
		}

		// Deferred hotReloadEffect constructed from temporary compiler & temporary host bridge
		// MUST run safely AFTER those temporaries are destroyed, rebinding reordered index 1 cleanly!
		auto deferredReload = [&]() {
			OrraScriptCompiler tempCompiler;
			ScriptHostBridge tempHost = ecsBridge.asHostBridge();
			return sys.hotReloadEffect( tempCompiler, std::string( kSysV2Reordered ), "sys_v2.os", &tempHost );
		}();

		auto reloadRes = deferredReload.run( engine::fx::Unit{} );
		require( bool( reloadRes ) && reloadRes.value().ok && !reloadRes.value().rolledBack &&
					 reloadRes.value().preservedGlobals == 1u,
				 "deferred hotReloadEffect succeeded after temporary compiler/host destroyed" );
		require( sys.bindingsValid(), "bindings rebound to new function index in V2" );

		require( bool( bus.tryPublish<ScriptSignalEvent>( scheduler.nowNs(), kGlobalDomain,
														  ScriptSignalEvent::make( "ping", 1, 5.0 ) ) ),
				 "publish ping after valid V2 reload" );
		require( scheduler.advanceBy( 1000ull ).effectErrors == 0u && rt.getGlobal( "hits" )->asInt() == 12,
				 "V2 reordered on_ping ran on preserved state (2 + 10 == 12)" );
	}

	std::cout << "[PASS] Suite 12: Event Tail Preservation, 64-bit Entity ID Validation & Atomic System Hot-Reload\n";
}

} // namespace

int main() {
	try {
		runSuite0ConfigMirror();
		runSuite1LanguageAndOptimizer();
		runSuite2ReflectedEcsIntegration();
		runSuite3Coroutines();
		runSuite4HotReloadAndSandbox();
		runSuite5Diagnostics();
		runSuite6VmZeroAlloc();
		runSuite7GameplayNodeGraph();
		runSuite8UnifiedSandboxedVm();
		runSuite9ExplicitEcsErrors();
		runSuite10AtomicHotReloadRollback();
		runSuite11MultiRateResidualAndEventDrivenScheduler();
		runSuite12EventTailEntityRangeAndAtomicRebind();
		std::cout << "ALL 13 ORRASCRIPT & GAMEPLAY NODEGRAPH SUITES PASSED\n";
		return 0;
	} catch ( const std::exception& ex ) {
		std::cerr << ex.what() << '\n';
		return 1;
	}
}
