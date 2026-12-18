// Persistence: where on its way from the artist to the picture a piece of an asset was lost.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Persistence/Diagnostics/AssetProvenanceAndTimeTravelRepro.hpp"

#include <array>
#include <cstdint>
#include <string>

using namespace engine::persistence::diagnostics;

namespace {

// An asset with one channel of each kind. All of them get through but the one named here.
struct Channel {
	AssetChannelKind channelKind = AssetChannelKind::TextureMap;
	// How many of the five stages it is seen at, from the first. With all five it gets through.
	uint32_t stagesReached = 2;
	// The stage from which something else stands in its place, with another hash. At SourceAuthored nothing does.
	PipelineStage replacedFrom = PipelineStage::SourceAuthored;
	bool authorizedOverride = false, degenerateFinalRender = false;
};

constexpr std::array<std::string_view, kAssetChannelKindCount> slots{ "bone_pelvis",		"bs_brow_raise",	 "mat_garment_shell",
																	  "uv_primary_0",		"groom_strand_width", "tex_albedo_srgb",
																	  "feat_subsurface_lut", "col_capsule_torso", "sock_footstep_l" };

const orra::bench::Bound diagnostics{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Persistence/Diagnostics/AssetProvenanceAndTimeTravelRepro.hpp",
			 "Asset channel provenance audit across five pipeline stages" )
		.config<AssetProvenanceAndTimeTravelReproConfig>()
		.input<Channel>()
		.limit( "stagesReached", 1, kPipelineStageCount )
		.answer( []( const Channel& in, const AssetProvenanceAndTimeTravelReproConfig& config ) -> DiagnosticsResult<ProvenanceAuditReport> {
			using Answer = DiagnosticsResult<ProvenanceAuditReport>;
			constexpr std::string_view asset = "character_rig";
			AssetProvenanceLedger ledger( config );
			if ( const auto known = ledger.registerAsset( asset, "dcc/character_rig.dcc", "cooked/character_rig.orck" ); !known )
				return Answer::failure( known.error() );
			const StageBounds3f bounds{ -.45f, 0.f, -.30f, .45f, 1.72f, .30f };
			for ( uint32_t i = 0; i < kAssetChannelKindCount; ++i ) {
				const AssetChannelKind kind = AssetChannelKind( i );
				const std::string_view slot = slots[i];
				const bool chosen = kind == in.channelKind;
				const PipelineStage last = chosen ? PipelineStage( in.stagesReached - 1u ) : PipelineStage::FinalRendered;
				const uint64_t authored = 0x1001'0000'A1B2'C3D4ull + 0x1000'0000'0000'0000ull * i;
				const uint32_t count = 6u + i;
				// What is seen at a stage: the authored piece, or what stands in for it from some stage on.
				const auto replaced = [&]( PipelineStage stage ) {
					return chosen && in.replacedFrom != PipelineStage::SourceAuthored && stage >= in.replacedFrom;
				};
				const auto hash = [&]( PipelineStage stage ) { return replaced( stage ) ? 0xDEAD'0000'BEEF'1234ull : authored; };
				const auto allowed = [&]( PipelineStage stage ) { return replaced( stage ) && in.authorizedOverride; };
				const auto why = [&]( PipelineStage stage ) { return std::string_view( allowed( stage ) ? "approved fallback" : "" ); };
				if ( const auto told = ledger.recordSourceAuthored( asset, slot, kind, "Source." + std::string( slot ), authored, count, bounds ); !told )
					return Answer::failure( told.error() );
				using enum PipelineStage;
				if ( last >= Exported )
					(void)ledger.recordExported( asset, slot, kind, "orck://" + std::string( slot ), hash( Exported ), count, allowed( Exported ), why( Exported ) );
				if ( last >= Imported )
					(void)ledger.recordImported( asset, slot, kind, "runtime://" + std::string( slot ), hash( Imported ), count, allowed( Imported ), why( Imported ) );
				if ( last >= BoundLive )
					(void)ledger.recordBoundLive( asset, slot, kind, "live_slot://" + std::string( slot ), hash( BoundLive ), count, allowed( BoundLive ), why( BoundLive ) );
				if ( last >= FinalRendered )
					(void)ledger.recordFinalRendered( asset, slot, kind, "draw_eval://" + std::string( slot ), hash( FinalRendered ), count,
													  !( chosen && in.degenerateFinalRender ), bounds, allowed( FinalRendered ), why( FinalRendered ) );
			}
			return ledger.auditAsset( asset );
		} )
		.sweep( "stagesReached", 1, kPipelineStageCount );
} };

} // namespace
