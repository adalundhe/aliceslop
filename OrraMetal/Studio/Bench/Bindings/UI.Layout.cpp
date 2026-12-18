// UI: where the boxes of a flexbox go. The engine draws them with Metal into the game's own targets; the layout is
// its own work on the CPU, and that is what runs here.

#include "Studio/Bench/Bind.hpp"
#include "Engine/UI/UiEngine.hpp"

#include <cstdint>
#include <vector>

using namespace engine::ui;

namespace {

// A container in a viewport of its own size, with its padding and the gap between its items.
struct Container {
	FlexDirection direction = FlexDirection::Row;
	FlexJustify justifyContent = FlexJustify::SpaceBetween;
	FlexAlign alignItems = FlexAlign::Center;
	float widthPx = 800.f, heightPx = 120.f, paddingPx = 12.f, gapPx = 8.f;
	float accessibilityScale = 1.f;
};

// So many items of one size, of which the second grows into what is left over, and every one may shrink to its
// least width.
struct Items {
	uint32_t count = 4;
	float basisPx = 150.f, heightPx = 60.f, minWidthPx = 40.f;
	float secondGrow = 1.f, shrink = 1.f;
};

struct Box {
	float xPx = 0.f, yPx = 0.f, widthPx = 0.f, heightPx = 0.f;
};

// Every item's box, and the few of them a chart follows.
struct Laid {
	float firstWidthPx = 0.f, secondWidthPx = 0.f, lastXPx = 0.f, lastRightPx = 0.f;
	Box container;
	std::vector<Box> items;
};

[[nodiscard]] Box boxOf( const UiRect& rect ) noexcept {
	return { rect.x, rect.y, rect.w, rect.h };
}

const orra::bench::Bound layout{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/UI/UiEngine.hpp", "Flexbox layout of a row that grows and shrinks" )
		.config<UiEngineConfig>()
		.input<Container>()
		.input<Items>( "items" )
		.limit( "widthPx", 0., 4096. )
		.limit( "heightPx", 0., 4096. )
		.limit( "paddingPx", 0., 256. )
		.limit( "gapPx", 0., 256. )
		.limit( "accessibilityScale", .25, 4. )
		.limit( "items.count", 0, 64 )
		.limit( "items.basisPx", 0., 2048. )
		.limit( "items.heightPx", 0., 2048. )
		.limit( "items.minWidthPx", 0., 2048. )
		.limit( "items.secondGrow", 0., 10. )
		.limit( "items.shrink", 0., 10. )
		.answer( []( const Container& in, const Items& items, const UiEngineConfig& config ) {
			UiLayoutEngine engine( config );
			engine.setAccessibilityScale( in.accessibilityScale );
			FlexStyle outer{};
			outer.direction = in.direction;
			outer.justifyContent = in.justifyContent;
			outer.alignItems = in.alignItems;
			outer.widthMode = outer.heightMode = SizeMode::FixedPx;
			outer.width = in.widthPx;
			outer.height = in.heightPx;
			outer.padding = { in.paddingPx, in.paddingPx, in.paddingPx, in.paddingPx };
			outer.gap = in.gapPx;
			const UiNodeId root = engine.createNode( outer );
			std::vector<UiNodeId> made;
			for ( uint32_t each = 0; each < items.count; ++each ) {
				FlexStyle item{};
				item.widthMode = item.heightMode = SizeMode::FixedPx;
				item.width = items.basisPx;
				item.height = items.heightPx;
				item.minWidth = items.minWidthPx;
				item.flexBasis = items.basisPx;
				item.flexGrow = each == 1 ? items.secondGrow : 0.f;
				item.flexShrink = items.shrink;
				made.push_back( engine.createNode( item ) );
				(void)engine.appendChild( root, made.back() );
			}
			engine.solveLayout( root, in.widthPx, in.heightPx );
			Laid out;
			out.container = boxOf( engine.rect( root ) );
			for ( const UiNodeId each : made )
				out.items.push_back( boxOf( engine.rect( each ) ) );
			if ( !made.empty() ) {
				out.firstWidthPx = engine.rect( made.front() ).w;
				out.lastXPx = engine.rect( made.back() ).x;
				out.lastRightPx = engine.rect( made.back() ).right();
			}
			if ( made.size() > 1 )
				out.secondWidthPx = engine.rect( made[1] ).w;
			return out;
		} )
		.sweep( "widthPx", 200., 1200. );
} };

} // namespace
