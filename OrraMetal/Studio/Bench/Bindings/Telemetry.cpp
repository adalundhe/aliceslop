// Telemetry: what the trace ring keeps, what a console line does, and what the debug pools hold and drop.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Telemetry/Console.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"
#include "Engine/Telemetry/Profiler.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace telemetry = engine::telemetry;
namespace fx = engine::fx;

namespace {

// --- The causal trace ring ---------------------------------------------------------------------------------
// Effects of three systems are run through the profiler's own wrapper, which writes down each with whether it
// succeeded. When they took place and how long they took is the machine's, and is left out.

enum class Fault : uint8_t { TargetGone };

struct Fight {
	uint32_t failEvery = 0;
};

struct Traffic {
	uint32_t recorded = 6000;
	uint32_t eventsPerTick = 12;
	uint32_t failEvery = 5;
};

struct Traced {
	uint64_t tick = 0;
	std::string_view sourceSystem, eventType;
	uint32_t sourceSystemId = 0, eventTypeId = 0, targetIndex = 0;
	bool succeeded = false;
};

// What the ring still holds, from the oldest to the newest, and the ticks of those two.
struct Kept {
	std::optional<uint64_t> oldestTick, newestTick;
	std::vector<Traced> entries;
};

[[nodiscard]] Traced traced( const telemetry::CausalTraceEntry& entry ) {
	return { entry.tick, entry.sourceSystem, entry.eventType, entry.sourceSystemId, entry.eventTypeId,
			 entry.targetEntity.index, entry.succeeded != 0 };
}

// --- The roofline ------------------------------------------------------------------------------------------

// The engine test's memory-bound kernel: one FLOP for a byte moved, in half a millisecond.
struct Kernel {
	double flops = 1.e8, bytesMoved = 1.e8, durationNs = 5.e5;
	bool isGpu = false;
};

struct Roofline {
	double achievedGflops = 0., achievedBandwidthGBs = 0., arithmeticIntensity = 0., ridgePoint = 0.;
	double ceilingGflops = 0., utilizationPct = 0.;
	bool memoryBound = false;
};

// --- The console -------------------------------------------------------------------------------------------

// The engine test's level-of-detail bias, written through its typed handle.
struct Variable {
	float requested = 99.5f, defaultValue = 1.f, minValue = .25f, maxValue = 4.f;
};

struct Stored {
	float value = 0.f;
	bool accepted = false, modified = false;
	uint64_t generation = 0;
};

// The lines of the engine's own test, and a few more that it answers or refuses. A line is chosen and not typed:
// the layer describes an array of characters as one of numbers, so a page cannot take text.
enum class Typed {
	AssignAboveRange,
	SetBelowRange,
	AssignNotANumber,
	AssignWord,
	AssignQuotedText,
	Query,
	ListByPrefix,
	Help,
	Command,
	UnknownSymbol,
	Blank,
	AssignBeyondFloatRange,
	AssignBeyondIntRange,
	AssignFraction,
	AssignTwoToSwitch,
};
constexpr std::string_view typedLines[] = {
	"r.lodBias 99.5",	   "set ai.maxAgents -50", "r.lodBias nan",		"ai.maxAgents notanumber",
	"r.qualityPreset \"Ultra High\" // the preset", "r.lodBias", "list r.", "help ai.maxAgents",
	"r.dumpStats meshlets", "r.vsync 1",			"   # nothing but a comment",
	"r.lodBias 1e39",		"ai.maxAgents 99999999999999999999", "ai.maxAgents 12.7", "r.shadows 2",
};
static_assert( std::size( typedLines ) == size_t( Typed::AssignTwoToSwitch ) + 1, "one line for each choice" );

struct Line {
	Typed line = Typed::AssignAboveRange;
};

// What was typed, what the console answered, and what its variables hold afterwards.
struct Said {
	std::string line, reply;
	float lodBias = 0.f;
	int32_t maxAgents = 0;
	bool shadows = false;
	std::string qualityPreset;
	uint64_t lodBiasGeneration = 0;
	std::vector<std::string> modified;
	uint64_t historyEntries = 0;
};

// --- The debug pools ---------------------------------------------------------------------------------------

// A frame's worth of shapes: spheres that last the frame, and arrows that stay for a while.
struct Load {
	uint32_t spheresPerFrame = 40, sphereSegments = 16;
	uint32_t retainedArrowsPerFrame = 20;
	float retainSec = 2.f;
	bool physicsShown = true, combatShown = true;
};

struct Frame {
	uint64_t lineVertices = 0, retainedLines = 0, droppedLinesTotal = 0;
};

enum class Shape { Sphere, Capsule, Aabb, Arrow };

struct Wire {
	Shape shape = Shape::Sphere;
	float radiusCm = 50.f, heightCm = 160.f;
	uint32_t segments = 12;
};

struct Vertex {
	simd_float3 posCm{}, direction{};
};

struct Tessellated {
	uint64_t droppedLines = 0;
	std::vector<Vertex> lineVertices;
};

const orra::bench::Bound bound{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Telemetry/Profiler.hpp", "Causal effect trace ring retention under overflow" )
		.config<telemetry::ProfilerConfig>()
		.input<Traffic>()
		.limit( "recorded", 0, 16384 )
		.limit( "eventsPerTick", 1, 256 )
		.limit( "failEvery", 0, 64 )
		.answer( []( const Traffic& in, const telemetry::ProfilerConfig& config ) {
			static constexpr const char* systems[] = { "CombatDomain", "RigidPhysics", "AnimationIK" };
			static constexpr const char* events[] = { "CombatImpact", "ContactManifold", "FootPlant" };
			telemetry::Profiler profiler( config );
			const Fight fight{ in.failEvery };
			for ( uint32_t i = 0; i < in.recorded; ++i ) {
				const uint32_t system = i % 3;
				const auto ran = profiler
									 .traceEffect( i / std::max( in.eventsPerTick, 1u ), systems[system], events[system],
												   telemetry::Entity{ i % 4, 1 },
												   fx::defer<uint32_t, Fault, Fight>( [i]( const Fight& at ) {
													   using Hit = fx::Result<uint32_t, Fault>;
													   return at.failEvery && i % at.failEvery == at.failEvery - 1
																  ? Hit::failure( Fault::TargetGone )
																  : Hit::success( i );
												   } ),
												   system + 1, 100 + system )
									 .run( fight );
				(void)ran;
			}
			Kept out;
			for ( const telemetry::CausalTraceEntry& entry : profiler.snapshotCausalTrace() )
				out.entries.push_back( traced( entry ) );
			if ( !out.entries.empty() ) {
				out.oldestTick = out.entries.front().tick;
				out.newestTick = out.entries.back().tick;
			}
			return out;
		} )
		.sweep( "recorded", 0, 8192 );

	bind.at( "OrraMetal/Engine/Telemetry/Profiler.hpp", "Roofline ceiling and utilisation of a compute kernel", "Roofline" )
		.config<telemetry::ProfilerConfig>()
		.input<Kernel>()
		.limit( "flops", 0., 1.e11 )
		.limit( "bytesMoved", 0., 1.e11 )
		.limit( "durationNs", 1., 1.e9 )
		.answer( []( const Kernel& in, const telemetry::ProfilerConfig& config ) {
			telemetry::Profiler profiler( config );
			const telemetry::RooflineSample sample =
				profiler.recordRoofline( "Kernel", in.flops, in.bytesMoved, in.durationNs, in.isGpu );
			return Roofline{ sample.achievedGflops, sample.achievedBandwidthGBs, sample.arithmeticIntensity,
							 sample.ridgePoint,		sample.ceilingGflops,		 sample.utilizationPct,
							 sample.memoryBound };
		} )
		.sweep( "flops", 1.e7, 1.6e9 );

	bind.at( "OrraMetal/Engine/Telemetry/Console.hpp", "Console variable clamping and change tracking" )
		.config<telemetry::ConsoleConfig>()
		.input<Variable>()
		.answer( []( const Variable& in, const telemetry::ConsoleConfig& config ) -> fx::Result<Stored, telemetry::ConsoleError> {
			using Answer = fx::Result<Stored, telemetry::ConsoleError>;
			telemetry::Console console( config );
			const auto made = console.registerFloat( "r.lodBias", in.defaultValue, in.minValue, in.maxValue, "Meshlet LOD bias" );
			if ( !made )
				return Answer::failure( made.error() );
			const telemetry::CVar<float> variable = made.value();
			const bool accepted = variable.set( in.requested );
			return Answer::success( Stored{ variable.get(), accepted, variable.isModified(), variable.generation() } );
		} )
		.sweep( "requested", -1., 6. );

	bind.at( "OrraMetal/Engine/Telemetry/Console.hpp", "Console line parsing, assignment and refusal", "Command line" )
		.config<telemetry::ConsoleConfig>()
		.input<Line>()
		.answer( []( const Line& in, const telemetry::ConsoleConfig& config ) -> fx::Result<Said, telemetry::ConsoleError> {
			using Answer = fx::Result<Said, telemetry::ConsoleError>;
			using Reply = fx::Result<std::string, telemetry::ConsoleError>;
			// The variables and the command of the engine's own test.
			telemetry::Console console( config );
			const auto shadows = console.registerBool( "r.shadows", true, "Enable shadow maps" );
			const auto lodBias = console.registerFloat( "r.lodBias", 1.f, .25f, 4.f, "Meshlet LOD bias" );
			const auto maxAgents = console.registerInt( "ai.maxAgents", 64, 1, 256, "Max concurrent HTN agents" );
			const auto preset = console.registerString( "r.qualityPreset", "High", "Active visual preset" );
			const auto command =
				console.registerCommand( "r.dumpStats", "Print renderer stats", []( std::span<const std::string_view> arguments ) {
					return Reply::success( arguments.empty() ? std::string( "summary" ) : std::string( arguments[0] ) );
				} );
			if ( !shadows )
				return Answer::failure( shadows.error() );
			if ( !lodBias )
				return Answer::failure( lodBias.error() );
			if ( !maxAgents )
				return Answer::failure( maxAgents.error() );
			if ( !preset )
				return Answer::failure( preset.error() );
			if ( !command )
				return Answer::failure( command.error() );

			const std::string_view line = typedLines[size_t( in.line ) % std::size( typedLines )];
			const Reply reply = console.execute( line );
			if ( !reply )
				return Answer::failure( reply.error() );
			Said out{ std::string( line ),	reply.value(),				   lodBias.value().get(), maxAgents.value().get(),
					  shadows.value().get(), preset.value().get(), lodBias.value().generation(), {},
					  console.history().size() };
			for ( const std::string_view name : console.modifiedCVars() )
				out.modified.emplace_back( name );
			return Answer::success( std::move( out ) );
		} );

	bind.at( "OrraMetal/Engine/Telemetry/DebugDraw.hpp", "Debug line pool under retained and burst load" )
		.config<telemetry::DebugDrawConfig>()
		.input<Load>()
		.limit( "spheresPerFrame", 0, 1024 )
		.limit( "sphereSegments", 0, 80 )
		.limit( "retainedArrowsPerFrame", 0, 512 )
		.limit( "retainSec", 0., 10. )
		.make( []( const telemetry::DebugDrawConfig& config ) { return telemetry::DebugDraw( config ); } )
		.step( []( telemetry::DebugDraw& draw, const Load& in, float dt ) {
			for ( uint32_t i = 0; i < in.spheresPerFrame; ++i )
				draw.addSphere( { 120.f * float( i ), 0.f, 50.f }, 50.f, telemetry::kColorYellow, telemetry::DebugCategory::Physics,
								in.sphereSegments );
			for ( uint32_t i = 0; i < in.retainedArrowsPerFrame; ++i )
				draw.addArrow( { 120.f * float( i ), 200.f, 0.f }, { 120.f * float( i ), 200.f, 100.f }, telemetry::kColorRed,
							   telemetry::DebugCategory::Combat, .18f, in.retainSec );
			draw.buildDrawLists( ( in.physicsShown ? telemetry::categoryBit( telemetry::DebugCategory::Physics ) : 0u ) |
								 ( in.combatShown ? telemetry::categoryBit( telemetry::DebugCategory::Combat ) : 0u ) );
			const Frame out{ draw.lineVertices().size(), draw.retainedLineCount(), draw.droppedLineCount() };
			draw.tick( dt );
			return out;
		} )
		// A second in which far more is drawn than the pool holds.
		.over( "spheresPerFrame", { { 0., 40. }, { 3., 40. }, { 3., 600. }, { 4., 600. }, { 4., 40. }, { 6., 40. } } )
		.during( 6., 60. );

	bind.at( "OrraMetal/Engine/Telemetry/DebugDraw.hpp", "Wire shape tessellation into line vertices", "Shape" )
		.config<telemetry::DebugDrawConfig>()
		.input<Wire>()
		.limit( "radiusCm", 0., 500. )
		.limit( "heightCm", 0., 500. )
		.limit( "segments", 0, 80 )
		.answer( []( const Wire& in, const telemetry::DebugDrawConfig& config ) {
			telemetry::DebugDraw draw( config );
			const telemetry::DebugCategory shown = telemetry::DebugCategory::Physics;
			switch ( in.shape ) {
				case Shape::Sphere:
					draw.addSphere( { 0.f, 0.f, in.heightCm * .5f }, in.radiusCm, telemetry::kColorYellow, shown, in.segments );
					break;
				case Shape::Capsule:
					draw.addCapsule( { 0.f, 0.f, 0.f }, { 0.f, 0.f, in.heightCm }, in.radiusCm, telemetry::kColorCyan, shown,
									 in.segments );
					break;
				case Shape::Aabb:
					draw.addAabb( { -in.radiusCm, -in.radiusCm, 0.f }, { in.radiusCm, in.radiusCm, in.heightCm },
								  telemetry::kColorGreen, shown );
					break;
				case Shape::Arrow:
					draw.addArrow( { 0.f, 0.f, 0.f }, { 0.f, 0.f, in.heightCm }, telemetry::kColorRed, shown );
					break;
			}
			draw.buildDrawLists();
			Tessellated out{ draw.droppedLineCount(), {} };
			for ( const telemetry::DebugVertex& vertex : draw.lineVertices() )
				out.lineVertices.push_back( { { vertex.x, vertex.y, vertex.z }, { vertex.nx, vertex.ny, vertex.nz } } );
			return out;
		} )
		.sweep( "segments", 0, 80 );
} };

} // namespace
