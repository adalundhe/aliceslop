// UI: what a colour becomes for a reader who cannot tell some colours apart, and how the glyphs of text share one
// texture as they come and go. Shaping text by direction needs typed text, which no page can offer yet.

#include "Studio/Bench/Bind.hpp"
#include "Engine/UI/Frontier/VectorSdfAndBidiUi.hpp"

#include <cstdint>
#include <memory>

using namespace engine::ui::frontier;

namespace {

// --- Colour vision ------------------------------------------------------------------------------------

// A colour in sRGB, each part from 0 to 1. As it stands it is the engine test's red alert.
struct Colour {
	float red01 = .9f, green01 = .12f, blue01 = .12f;
};

struct Reader {
	Colour colour;
	ColorVisionMode mode = kColorVisionDeuteranopia;
	float highContrastGain = 1.35f;
};

// The colour drawn in its place, and the matrix the mode corrects by.
struct Corrected {
	VsdfFloat3 rgb{};
	ColorVisionMatrix matrix{};
};

// --- The glyph atlas ----------------------------------------------------------------------------------

// Text drawn frame after frame at one size: a few glyphs in every frame's text, refreshed every so many frames, and
// so many new ones a frame that the atlas fills and has to let the least recently used go.
struct Stream {
	float fontSizePx = 22.f;
	uint32_t hotGlyphs = 6, refreshEveryFrames = 5, newGlyphsPerFrame = 4;
};

struct Atlas {
	SkylineGlyphAtlas atlas;
	uint64_t frame = 0;
	uint32_t streamed = 0, refused = 0;
};

// What the atlas holds after a frame, as it counts it.
struct Held {
	uint32_t activeGlyphs = 0, hotGlyphsResident = 0, refusedGlyphs = 0;
	uint64_t evictions = 0, repacks = 0, memoryBytes = 0;
	// Rows of the texture the frame's new glyphs changed, which have to be sent to the GPU again.
	uint32_t dirtyRows = 0;
	// Where the frame's newest glyph went in the atlas, in pixels.
	uint32_t lastX = 0, lastY = 0, lastWidth = 0, lastHeight = 0;
};

const orra::bench::Bound vector{ []( orra::bench::Bindings& bind ) {
	constexpr std::string_view header = "OrraMetal/Engine/UI/Frontier/VectorSdfAndBidiUi.hpp";

	bind.at( header, "Daltonization and high-contrast correction of a UI colour" )
		.input<Reader>()
		.limit( "highContrastGain", 1., 4. )
		.answer( []( const Reader& in ) {
			return Corrected{ applyDaltonizationCpu( VsdfFloat3{ in.colour.red01, in.colour.green01, in.colour.blue01 }, in.mode,
													 in.highContrastGain ),
							  makeColorVisionMatrix( in.mode ) };
		} )
		.sweep( "colour.green01", 0., 1. );

	bind.at( header, "Skyline glyph atlas packing with LRU eviction", "Atlas" )
		.config<VectorSdfAndBidiUiConfig>()
		.input<Stream>()
		.limit( "fontSizePx", 4., 128. )
		.limit( "hotGlyphs", 0, 64 )
		.limit( "refreshEveryFrames", 1, 600 )
		.limit( "newGlyphsPerFrame", 0, 64 )
		.make( []( const VectorSdfAndBidiUiConfig& config ) {
			auto made = std::make_unique<Atlas>();
			made->atlas.reset( config );
			return made;
		} )
		.step( []( Atlas& made, const Stream& in ) {
			made.atlas.beginFrame( ++made.frame );
			if ( made.frame == 1 || made.frame % in.refreshEveryFrames == 0 ) {
				for ( uint32_t each = 0; each < in.hotGlyphs; ++each )
					made.refused += !made.atlas.acquireGlyph( char32_t( U'A' + each ), in.fontSizePx, 0.f );
			}
			const GlyphAtlasSlot* last = nullptr;
			made.atlas.clearDirty();
			for ( uint32_t each = 0; each < in.newGlyphsPerFrame; ++each ) {
				// Cyrillic and on, as the engine test streams them.
				last = made.atlas.acquireGlyph( char32_t( 0x0400u + made.streamed++ ), in.fontSizePx, 0.f );
				made.refused += !last;
			}
			Held out;
			out.activeGlyphs = made.atlas.activeGlyphCount();
			for ( uint32_t each = 0; each < in.hotGlyphs; ++each )
				out.hotGlyphsResident += made.atlas.contains( char32_t( U'A' + each ), in.fontSizePx, 0u );
			out.refusedGlyphs = made.refused;
			out.evictions = made.atlas.evictionCount();
			out.repacks = made.atlas.repackCount();
			out.memoryBytes = made.atlas.memoryBytes();
			out.dirtyRows = made.atlas.isDirty() ? made.atlas.dirtyMaxY() - made.atlas.dirtyMinY() : 0u;
			if ( last ) {
				out.lastX = last->x;
				out.lastY = last->y;
				out.lastWidth = last->width;
				out.lastHeight = last->height;
			}
			return out;
		} )
		.during( 6., 60. );
} };

} // namespace
