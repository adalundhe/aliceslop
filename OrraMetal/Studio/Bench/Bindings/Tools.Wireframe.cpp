// Tools: whether a body stands over its feet, as the anatomical wireframe studio draws it. The studio's renderer needs
// Metal and the game's targets; the support polygon, the balance check and the primitives it emits are its own work
// on the CPU, and that is what runs here.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Tools/AnatomicalWireframeStudio.hpp"

#include <cstdint>
#include <vector>

using namespace engine::tools::modeling;

namespace {

// Two feet on a floor, each touching it at its heel and at its toe, so far apart and so long; the left one may be set
// ahead or lifted. The centre of mass stands over the floor at comXCm (forward) and comYCm (to the left).
struct Stance {
	float stanceWidthCm = 22.f, footLengthCm = 24.f, leftFootAheadCm = 0.f;
	bool leftFootDown = true, rightFootDown = true;
	float comXCm = 3.f, comYCm = 0.f, comHeightCm = 95.f;
};

struct HullPoint {
	float xCm = 0.f, yCm = 0.f;
};

// What the studio decides and emits, and the support polygon it decides by.
struct Balanced {
	bool comInsideSupport = false;
	uint32_t hullVertices = 0;
	std::vector<HullPoint> supportHull;
	uint32_t overlayPrimitives = 0, droppedPrimitives = 0;
};

[[nodiscard]] std::vector<ContactSample> feet( const Stance& in ) {
	std::vector<ContactSample> out;
	const auto foot = [&]( float aheadCm, float sideCm, AnatomicalSide side ) {
		ContactSample heel{}, toe{};
		heel.worldPosCm = V3{ aheadCm - .3f * in.footLengthCm, sideCm, 0.f };
		toe.worldPosCm = V3{ aheadCm + .7f * in.footLengthCm, sideCm, 0.f };
		heel.side = toe.side = side;
		out.push_back( heel );
		out.push_back( toe );
	};
	if ( in.leftFootDown )
		foot( in.leftFootAheadCm, .5f * in.stanceWidthCm, AnatomicalSide::Left );
	if ( in.rightFootDown )
		foot( 0.f, -.5f * in.stanceWidthCm, AnatomicalSide::Right );
	return out;
}

const orra::bench::Bound wireframe{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Tools/AnatomicalWireframeStudio.hpp", "Support polygon and centre-of-mass balance check" )
		.config<AnatomicalWireframeStudioConfig>()
		.input<Stance>()
		.limit( "stanceWidthCm", 0., 120. )
		.limit( "footLengthCm", 1., 40. )
		.limit( "leftFootAheadCm", -100., 100. )
		.limit( "comXCm", -100., 100. )
		.limit( "comYCm", -100., 100. )
		.limit( "comHeightCm", 0., 250. )
		.answer( []( const Stance& in, const AnatomicalWireframeStudioConfig& config ) {
			AnatomicalWireframeStudio studio( config );
			studio.reserveFromConfig();
			studio.beginFrame();
			const std::vector<ContactSample> contacts = feet( in );
			Balanced out;
			studio.emitContactsAndSupport( contacts, V3{ in.comXCm, in.comYCm, in.comHeightCm }, &out.comInsideSupport );
			out.overlayPrimitives = studio.overlayPrimitiveCount();
			out.droppedPrimitives = studio.droppedPrimitives();
			// The polygon the check was made against, by the same function of the engine.
			std::vector<V2> points, sorted, hull;
			for ( const ContactSample& each : contacts )
				points.push_back( V2{ each.worldPosCm.x, each.worldPosCm.y } );
			computeConvexSupportHull2D( points, sorted, hull );
			out.hullVertices = uint32_t( hull.size() );
			for ( const V2 each : hull )
				out.supportHull.push_back( { each.x, each.y } );
			return out;
		} )
		.sweep( "comXCm", -30., 40. );
} };

} // namespace
