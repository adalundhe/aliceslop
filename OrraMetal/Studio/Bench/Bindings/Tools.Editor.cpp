// Tools: what the scene editor's translate handle does with a drag, and how many undo steps the drag becomes. The
// picking kernel needs Metal; the handle's solver and the undo journal are CPU work, and that is what runs here.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Tools/Editor/SceneEditorAndPrefabCore.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <variant>

using namespace engine::tools::editor;

namespace {

// The engine test's view: a camera at (0, -10, 5) m looking down towards the origin, 60 degrees high on 1080 rows,
// and an object at (1, 2, 0.5) m whose handle is grabbed half a metre along x. The pointer has since moved so far
// along x and up in the world. A grid increment of 0 takes the config's.
struct Drag {
	GizmoAxisKind axis = kAxisX;
	bool localSpace = false;
	float pointerAlongXM = 3.37f, pointerUpM = 0.f;
	bool enableGridSnap = true;
	float gridIncrementM = 0.f;
};

// Where the object goes, and how large the handle is drawn in the world so that it keeps its size on screen.
struct Dragged {
	bool dragActive = false;
	float gizmoWorldRadiusM = 0.f;
	GizmoDragResult result{};
};

// --- Undo ---------------------------------------------------------------------------------------------

// Somebody drags an object along x while holding the handle: each frame held is one edit of its own transaction, so
// far each time. The journal joins edits closer in time than its window into one undo step.
struct Hand {
	bool holding = false;
	double stepM = .05;
};

struct Journal {
	TransactionalUndoJournal journal;
	double positionM = 0.;
	uint64_t refused = 0;
};

// What one undo would take back, and what the journal keeps.
struct Kept {
	uint32_t undoDepth = 0, redoDepth = 0;
	uint64_t coalescedEdits = 0, evictedTransactions = 0, refusedEdits = 0;
	uint32_t lastStepEdits = 0;
	double positionM = 0., lastStepFromM = 0.;
};

const orra::bench::Bound editor{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Tools/Editor/SceneEditorAndPrefabCore.hpp", "Translate handle drag with grid snapping" )
		.config<SceneEditorAndPrefabCoreConfig>()
		.input<Drag>()
		.limit( "pointerAlongXM", -20., 20. )
		.limit( "pointerUpM", -20., 20. )
		.limit( "gridIncrementM", 0., 10. )
		.make( []( const SceneEditorAndPrefabCoreConfig& config ) { return ViewportGizmoSolver( config ); } )
		.answer( []( const ViewportGizmoSolver& solver, const Drag& in ) {
			const simd_float3 camera{ 0.f, -10.f, 5.f }, forward = simd_normalize( simd_make_float3( 0.f, 10.f, -5.f ) );
			const float fovYRad = 60.f * kEditorDegToRad, rows = 1080.f;
			EditorTransform start{};
			start.position = simd_make_float3( 1.f, 2.f, .5f );
			const simd_float3 grabbed = simd_make_float3( 1.5f, 2.f, .5f );
			const EditorRay grab{ camera, simd_normalize( grabbed - camera ) };
			const GizmoDragState state =
				solver.beginDrag( kGizmoTranslate, in.axis, in.localSpace, start, grab, camera, forward, fovYRad, rows );
			const simd_float3 pointer = grabbed + simd_make_float3( in.pointerAlongXM, 0.f, in.pointerUpM );
			GizmoSnapSettings snap{};
			snap.enableGridSnap = in.enableGridSnap;
			snap.gridIncrementM = in.gridIncrementM;
			Dragged out;
			out.dragActive = state.active;
			out.gizmoWorldRadiusM = state.gizmoWorldRadius;
			out.result = solver.updateDrag( state, EditorRay{ camera, simd_normalize( pointer - camera ) }, snap );
			return out;
		} )
		.sweep( "pointerAlongXM", 0., 2. );

	bind.at( "OrraMetal/Engine/Tools/Editor/SceneEditorAndPrefabCore.hpp", "Undo steps from a drag joined by time window", "Undo" )
		.config<SceneEditorAndPrefabCoreConfig>()
		.input<Hand>()
		.limit( "stepM", -10., 10. )
		.make( []( const SceneEditorAndPrefabCoreConfig& config ) {
			auto made = std::make_unique<Journal>();
			made->journal = TransactionalUndoJournal( config );
			return made;
		} )
		.step( []( Journal& made, const Hand& in, const orra::bench::Moment& now ) {
			if ( in.holding ) {
				const uint64_t atMs = uint64_t( std::llround( now.seconds * 1000. ) );
				const double from = made.positionM, to = from + in.stepM;
				const bool kept = made.journal.beginTransaction( "Drag", atMs, true ) &&
								  made.journal.recordPropertyChange( 101u, "position.x", PropertyValue{ from }, PropertyValue{ to }, atMs ) &&
								  made.journal.commitTransaction();
				made.refused += !kept;
				if ( kept )
					made.positionM = to;
			}
			Kept out;
			out.undoDepth = uint32_t( made.journal.undoDepth() );
			out.redoDepth = uint32_t( made.journal.redoDepth() );
			out.coalescedEdits = made.journal.coalescedEditCount();
			out.evictedTransactions = made.journal.evictedTransactionCount();
			out.refusedEdits = made.refused;
			out.positionM = made.positionM;
			if ( const UndoTransaction* last = made.journal.peekUndo() ) {
				out.lastStepEdits = uint32_t( last->changes.size() );
				if ( !last->changes.empty() && last->changes.front().oldValue )
					if ( const double* was = std::get_if<double>( &*last->changes.front().oldValue ) )
						out.lastStepFromM = *was;
			}
			return out;
		} )
		// A drag of a second; let go for 0.2 s and grab again; let go for 0.8 s and grab again; once more after 0.5 s.
		.over( "holding", { { 0., 0. }, { .5, 0. }, { .5, 1. }, { 1.5, 1. }, { 1.5, 0. }, { 1.7, 0. }, { 1.7, 1. }, { 2.2, 1. },
							{ 2.2, 0. }, { 3., 0. }, { 3., 1. }, { 3.5, 1. }, { 3.5, 0. }, { 4., 0. }, { 4., 1. }, { 4.2, 1. }, { 4.2, 0. } } )
		.during( 5., 60. );
} };

} // namespace
