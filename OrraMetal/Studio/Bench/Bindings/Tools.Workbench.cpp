// Tools: what the character workbench shows a reviewer: how close a joint is to its limit and how much a bone
// weighs on the skin, as colours; the cameras of a blocking review; and the book that keeps approved poses apart
// from the transitions proposed between them.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Tools/CharacterWorkbench.hpp"

#include <cstdint>
#include <string>
#include <vector>

using namespace engine::tools;
namespace fx = engine::fx;

namespace {

// --- Heatmaps -----------------------------------------------------------------------------------------

// How much of its range a joint uses (1 is at its limit), and how much a bone weighs on a vertex.
struct Heat {
	float jointUtilization = .8f, skinWeight = .6f;
};

// A colour as the debug overlay packs it, and its three parts.
struct Rgb {
	uint32_t rgba8 = 0, red = 0, green = 0, blue = 0;
};

struct Ramps {
	Rgb joint, skin;
};

[[nodiscard]] Rgb unpacked( uint32_t packed ) noexcept {
	return { packed, packed & 0xFFu, ( packed >> 8u ) & 0xFFu, ( packed >> 16u ) & 0xFFu };
}

// --- Cameras ------------------------------------------------------------------------------------------

struct Framing {
	WorkbenchViewPreset preset = WorkbenchViewPreset::TrueSideView;
	V3 subjectCenterCm{ 0.f, 0.f, 90.f };
	float aspect = 16.f / 9.f;
};

// The camera, and the world directions its view matrix takes to the right and up of the picture: its rows.
struct Framed {
	WorkbenchCamera camera;
	V3 screenRight{}, screenUp{};
};

// --- The pose book ------------------------------------------------------------------------------------

// So many approved poses, then one proposed transition of so many numbered frames between two of them. Approving the
// first pose's name again, or proposing from an approval that is not there, is refused; so is more than the config
// allows.
struct Book {
	uint32_t approvedPoses = 2, proposedFrames = 4;
	uint32_t fromApprovalId = 1, toApprovalId = 2;
	bool approveFirstNameAgain = false, clearProposals = false;
	V3 centerOfMassCm{ 2.f, 0.f, 95.f };
};

struct Booked {
	uint32_t approvedPoses = 0, proposedTransitions = 0, transitionId = 0;
	// The comparison strip of the transition as the book exports it.
	std::string comparisonStripCsv;
};

const orra::bench::Bound workbench{ []( orra::bench::Bindings& bind ) {
	constexpr std::string_view header = "OrraMetal/Engine/Tools/CharacterWorkbench.hpp";

	bind.at( header, "Joint-limit and skin-weight heatmap colour ramps" )
		.config<CharacterWorkbenchConfig>()
		.input<Heat>()
		.limit( "jointUtilization", 0., 2. )
		.limit( "skinWeight", 0., 1. )
		.make( []( const CharacterWorkbenchConfig& config ) { return CharacterWorkbench( config ); } )
		.answer( []( const CharacterWorkbench& bench, const Heat& in ) {
			return Ramps{ unpacked( bench.jointViolationHeatmapColor( in.jointUtilization ) ),
						  unpacked( CharacterWorkbench::skinWeightHeatmapColor( in.skinWeight ) ) };
		} )
		.sweep( "jointUtilization", 0., 1.2 );

	bind.at( header, "Review camera of a blocking view preset", "Camera" )
		.config<CharacterWorkbenchConfig>()
		.input<Framing>()
		.limit( "aspect", .25, 4. )
		.make( []( const CharacterWorkbenchConfig& config ) { return CharacterWorkbench( config ); } )
		.answer( []( const CharacterWorkbench& bench, const Framing& in ) {
			Framed out;
			out.camera = bench.makeCameraPreset( in.preset, in.subjectCenterCm, in.aspect );
			const simd_float4x4& view = out.camera.viewMatrix;
			out.screenRight = V3{ view.columns[0].x, view.columns[1].x, view.columns[2].x };
			out.screenUp = V3{ view.columns[0].y, view.columns[1].y, view.columns[2].y };
			return out;
		} );

	bind.at( header, "Approved poses kept apart from proposed transitions", "PoseBook" )
		.config<CharacterWorkbenchConfig>()
		.input<Book>()
		.limit( "approvedPoses", 0, 300 )
		.limit( "proposedFrames", 0, 64 )
		.limit( "fromApprovalId", 0, 300 )
		.limit( "toApprovalId", 0, 300 )
		.answer( []( const Book& in, const CharacterWorkbenchConfig& config ) -> fx::Result<Booked, WorkbenchError> {
			using Answer = fx::Result<Booked, WorkbenchError>;
			PoseBook book( config );
			// No skeleton: a snapshot then holds its frame, label, phase and centre of mass, and no bones.
			const PoseBuffer pose{};
			for ( uint32_t each = 1; each <= in.approvedPoses; ++each ) {
				const auto approved = book.approvePose(
					"pose_" + std::to_string( each ),
					PoseBook::captureSnapshot( 0u, "pose_" + std::to_string( each ), BlockingPhase::ApprovedKey, pose, in.centerOfMassCm ) );
				if ( !approved )
					return Answer::failure( approved.error() );
			}
			if ( in.approveFirstNameAgain ) {
				const auto again = book.approvePose(
					"pose_1", PoseBook::captureSnapshot( 0u, "pose_1", BlockingPhase::ApprovedKey, pose, in.centerOfMassCm ) );
				if ( !again )
					return Answer::failure( again.error() );
			}
			// Frames numbered from 1, through the phases of a blocked step in their order.
			std::vector<PoseSnapshotRecord> frames;
			for ( uint32_t each = 1; each <= in.proposedFrames; ++each ) {
				const BlockingPhase phase = BlockingPhase( 1u + ( each - 1u ) % 6u );
				frames.push_back(
					PoseBook::captureSnapshot( each, std::string( blockingPhaseName( phase ) ), phase, pose, in.centerOfMassCm ) );
			}
			const auto proposed = book.addProposedTransition( "transition", in.fromApprovalId, in.toApprovalId, std::move( frames ) );
			if ( !proposed )
				return Answer::failure( proposed.error() );
			Booked out;
			out.transitionId = proposed.value();
			out.comparisonStripCsv = book.exportComparisonStripCsv( proposed.value() );
			if ( in.clearProposals )
				book.clearProposals();
			out.approvedPoses = uint32_t( book.approvedPoses().size() );
			out.proposedTransitions = uint32_t( book.proposedTransitions().size() );
			return Answer::success( out );
		} )
		.sweep( "approvedPoses", 0, 200 );
} };

} // namespace
