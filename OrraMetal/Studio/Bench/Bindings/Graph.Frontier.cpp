// Graph: what the compiler makes of a node graph, one node at a time, and what changed between two of them.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Graph/Frontier/NodeGraphDebuggerAndGpuBackend.hpp"

using namespace engine::graph::frontier;
using Config = NodeGraphDebuggerAndGpuBackendConfig;

namespace {

// --- Compiling ----------------------------------------------------------------------------------------

// out = | op( x ) * scale + ( bias + 1 ) |, with constants to fold, branches nobody uses and a subgraph.
struct Source {
	IrOp op = IrOp::Sin;
	float scale = 3.f, bias = .5f;
	uint32_t constantChain = 3, deadBranches = 4;
	// Feeds the sum back into the product.
	bool cycle = false;
};

struct Sample {
	float x = .7f;
};

[[nodiscard]] GraphIr graphOf( const Source& in ) {
	GraphIr inner;
	inner.name = "Magnitude";
	inner.connect( inner.addInput( 1u, 0u, PortType::Float, "v" ), inner.addOp( 2u, IrOp::Abs, PortType::Float, "abs" ), 0u );
	inner.connect( 2u, inner.addOutput( 3u, 0u, PortType::Float, "out" ), 0u );
	GraphIr graph;
	graph.name = "Shade";
	const uint32_t subgraph = graph.addSubgraph( std::move( inner ) );
	graph.addInput( 1u, 0u, PortType::Float, "x" );
	graph.addOp( 2u, in.op, PortType::Float, "op" );
	graph.connect( 1u, 2u, 0u );
	graph.addConstant( 3u, IrValue::makeFloat( in.scale ), "scale" );
	graph.addOp( 4u, IrOp::Mul, PortType::Float, "scaled" );
	graph.connect( 2u, 4u, 0u );
	graph.connect( 3u, 4u, 1u );
	graph.addConstant( 5u, IrValue::makeFloat( in.bias ), "bias" );
	graph.addConstant( 6u, IrValue::makeFloat( 1.f ), "one" );
	uint32_t id = 10u, constant = 5u;
	for ( uint32_t i = 0; i < in.constantChain; ++i, ++id ) {
		// The first adds one, and those after it multiply by it.
		graph.addOp( id, i ? IrOp::Mul : IrOp::Add, PortType::Float, "constant" );
		graph.connect( constant, id, 0u );
		graph.connect( 6u, id, 1u );
		constant = id;
	}
	graph.addOp( 7u, IrOp::Add, PortType::Float, "sum" );
	graph.connect( in.cycle ? 7u : 4u, 7u, 0u );
	graph.connect( constant, 7u, 1u );
	graph.addSubgraphCall( 8u, subgraph, PortType::Float, "magnitude" );
	graph.connect( 7u, 8u, 0u );
	graph.addOutput( 9u, 0u, PortType::Float, "out" );
	graph.connect( 8u, 9u, 0u );
	for ( uint32_t i = 0; i < in.deadBranches; ++i, ++id ) {
		graph.addOp( id, IrOp::Cos, PortType::Float, "unused" );
		graph.connect( 1u, id, 0u );
	}
	return graph;
}

// The compiled graph, and what the two backends wrote for it.
struct Compiled {
	CompiledGraphIr graph;
	size_t cppSourceBytes = 0, metalSourceBytes = 0;
};

struct Node {
	uint32_t originalNodeId = 0;
	IrOp op{};
	// The nodes it takes its inputs from, by their places in this list.
	std::string arguments;
	float constant = 0.f;
};

struct Told {
	float out = 0.f;
	OptimizationStats stats{};
	size_t cppSourceBytes = 0, metalSourceBytes = 0, inputStructStrideBytes = 0, memoryFootprintBytes = 0;
	std::vector<Node> nodes;
};

// --- Debugging ----------------------------------------------------------------------------------------

struct Break {
	float x = 1.f, threshold = 6.f;
	BreakpointCondition condition = BreakpointCondition::Greater;
};

// y = 3 x + 2, from the engine's own test, with a breakpoint on the product.
struct Debugging {
	CompiledGraphIr graph;
	GraphDebugSession session;
	GraphDebugStepper stepper;
};

struct Stepped {
	uint64_t evalSequence = 0;
	uint32_t nodeId = 0;
	IrOp op{};
	float value = 0.f;
	bool hitBreakpoint = false;
	DebugStepState state{};
	uint64_t droppedSnapshots = 0;
};

[[nodiscard]] GraphIr line() {
	GraphIr graph;
	graph.name = "Line";
	graph.addInput( 1u, 0u, PortType::Float, "x" );
	graph.addConstant( 2u, IrValue::makeFloat( 3.f ), "scale" );
	graph.addOp( 3u, IrOp::Mul, PortType::Float, "product" );
	graph.addConstant( 4u, IrValue::makeFloat( 2.f ), "bias" );
	graph.addOp( 5u, IrOp::Add, PortType::Float, "sum" );
	graph.addOutput( 6u, 0u, PortType::Float, "y" );
	graph.connect( 1u, 3u, 0u );
	graph.connect( 2u, 3u, 1u );
	graph.connect( 3u, 5u, 0u );
	graph.connect( 4u, 5u, 1u );
	graph.connect( 5u, 6u, 0u );
	return graph;
}

// --- Comparing ----------------------------------------------------------------------------------------

// What was done to that graph since.
struct Edit {
	float scale = 3.f, movedOnCanvas = 640.f;
	bool replaceBias = true, sumIsMax = true;
};

const orra::bench::Bound frontier{ []( orra::bench::Bindings& bind ) {
	constexpr std::string_view header = "OrraMetal/Engine/Graph/Frontier/NodeGraphDebuggerAndGpuBackend.hpp";

	bind.at( header, "Node graph folding, dead code and native codegen" )
		.config<Config>()
		.input<Sample>()
		.input<Source>()
		.limit( "constantChain", 0, 40 )
		.limit( "deadBranches", 0, 40 )
		.make( []( const Source& in, const Config& config ) -> GraphResult<Compiled> {
			auto compiled = compileGraphIr( graphOf( in ), config );
			if ( !compiled )
				return GraphResult<Compiled>::failure( compiled.error() );
			const auto cpp = emitNativeCpp( compiled.value(), config.codegen );
			if ( !cpp )
				return GraphResult<Compiled>::failure( cpp.error() );
			const auto metal = emitNativeMetal( compiled.value(), config.codegen );
			if ( !metal )
				return GraphResult<Compiled>::failure( metal.error() );
			return graphOk<Compiled>( { std::move( compiled ).value(), cpp.value().size(), metal.value().size() } );
		} )
		.answer( []( const Compiled& made, const Sample& in ) {
			Told told;
			const std::array<IrValue, 1> inputs{ IrValue::makeFloat( in.x ) };
			std::array<IrValue, 1> outputs{};
			std::vector<IrValue> scratch( made.graph.nodes.size() );
			made.graph.evaluateCpuWithScratch( inputs, outputs, scratch );
			told.out = outputs[0].f[0];
			told.stats = made.graph.stats;
			told.cppSourceBytes = made.cppSourceBytes;
			told.metalSourceBytes = made.metalSourceBytes;
			told.inputStructStrideBytes = made.graph.inputStructStrideBytes;
			told.memoryFootprintBytes = made.graph.memoryFootprintBytes();
			for ( const CompiledNode& node : made.graph.nodes ) {
				Node row{ node.originalNodeId, node.op, {}, node.constValue.f[0] };
				for ( uint8_t i = 0; i < node.argCount; ++i )
					row.arguments += ( i ? ", " : "" ) + std::to_string( node.argIndices[i] );
				told.nodes.push_back( std::move( row ) );
			}
			return told;
		} )
		.sweep( "x", -6., 6. );

	bind.at( header, "Node-by-node stepping and conditional breakpoint", "Debugger" )
		.config<Config>()
		.input<Break>()
		.make( []( const Break& in, const Config& config ) -> GraphResult<std::unique_ptr<Debugging>> {
			using Made = GraphResult<std::unique_ptr<Debugging>>;
			auto compiled = compileGraphIr( line(), config );
			if ( !compiled )
				return Made::failure( compiled.error() );
			auto made = std::make_unique<Debugging>();
			made->graph = std::move( compiled ).value();
			(void)made->session.attach( config.debugger );
			if ( const auto added = made->session.addNodeBreakpoint( 3u, in.condition, in.threshold ); !added )
				return Made::failure( added.error() );
			return Made::success( std::move( made ) );
		} )
		// One step is one node. After the last of them the graph is begun again, with x as it is by then.
		.step( []( Debugging& debugging, const Break& in ) {
			const DebugStepState was = debugging.stepper.state();
			const bool atEnd = debugging.stepper.cursor() >= debugging.graph.nodes.size();
			if ( was == DebugStepState::Idle || atEnd )
				debugging.stepper.begin( debugging.graph, std::array<IrValue, 1>{ IrValue::makeFloat( in.x ) }, 1u, debugging.session );
			Stepped out;
			out.state = debugging.stepper.stepOne( debugging.session );
			if ( WireSnapshot snapshot; debugging.session.tryPopSnapshot( snapshot ) ) {
				out.evalSequence = snapshot.evalSequence;
				out.nodeId = snapshot.nodeId;
				out.op = debugging.graph.nodes[snapshot.stepIndex].op;
				out.value = snapshot.value.scalarForBreakpoint();
				out.hitBreakpoint = snapshot.hitBreakpoint;
			}
			out.droppedSnapshots = debugging.session.droppedSnapshots();
			return out;
		} )
		.over( "x", { { 0., 1. }, { 34., 3. } } )
		.during( 34., 1. );

	bind.at( header, "Semantic difference between two graph versions", "Diff" )
		.config<Config>()
		.input<Edit>()
		.limit( "scale", -10., 10. )
		.answer( []( const Edit& in, const Config& config ) {
			const GraphIr before = line();
			GraphIr after = before;
			for ( IrNode& node : after.nodes ) {
				node.canvasX += in.movedOnCanvas;
				if ( node.id == 2u )
					node.constValue = IrValue::makeFloat( in.scale );
				if ( node.id == 5u && in.sumIsMax )
					node.op = IrOp::Max;
			}
			if ( in.replaceBias ) {
				std::erase_if( after.nodes, []( const IrNode& node ) { return node.id == 4u; } );
				after.addConstant( 7u, IrValue::makeFloat( 4.f ), "new bias" );
				for ( IrEdge& edge : after.edges )
					if ( edge.srcNodeId == 4u )
						edge.srcNodeId = 7u;
			}
			return diffGraphIr( before, after, config.diff );
		} );
} };

} // namespace
