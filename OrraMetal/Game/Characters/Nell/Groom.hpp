#pragma once
#include "Game/Runtime/Shared.h"
#include "Game/Characters/Nell/StrandStudy.hpp"
#include <memory>
#include "Game/Characters/Nell/Crown.hpp"
#include <span>
#include <stdexcept>
#include <array>
#include <cstddef>

namespace orra {
// Draw indexed ribbon triangles. Each knot has a left and right edge, so
// vertex_id >> 1 addresses the knot and vertex_id & 1 chooses the edge.
struct Knot {
	V4 p; // fitted head bind position and native radius, cm
	V4 t; // root-to-tip unit tangent and longitudinal parameter
	V4 d; // linear pigment and group (0 NL01, 1 loose, 2/3 representative, 4–7 fade out in order)
};
static_assert( sizeof( Knot ) == 48 );

// Each density level ends at a whole strand. The innermost split is
// immutable, so pressure can select a cheaper vertex function without
// changing the order of floating point additions in translucent coverage.
struct RibbonLayout {
	using Ends = std::array<uint32_t, RibbonModes>;
	static constexpr unsigned wideStage = 4;
	std::array<Ends, wideStage + 1> full{};
	Ends wide{};

	template <class Draw> void visit( unsigned stage, bool loaded, const Draw& draw ) const {
		if ( stage > wideStage )
			throw std::out_of_range( "Nell ribbon density stage" );
		uint32_t first = 0;
		auto submit = [&]( RibbonMotion mode, uint32_t end ) {
			if ( end != first )
				draw( mode, first, end - first );
			first = end;
		};
		auto band = [&]( const Ends& end ) {
			if ( loaded )
				submit( RibbonRear, end[RibbonRear] );
			submit( loaded ? RibbonSupport : RibbonRear, end[RibbonSupport] );
			submit( RibbonFree, end[RibbonFree] );
		};
		if ( stage == wideStage ) {
			band( wide );
		} else {
			for ( unsigned i = 0; i <= wideStage - stage; ++i )
				band( full[i] );
		}
	}
};

// Keep the source motion family through load-time subdivision and new
// skin attachments. Fixed spans precede the original material root.
struct FibrePath {
	uint8_t bank{}, fixed{};
	// Cycles Curves Info Q16 plus one. Zero identifies a path with
	// explicit pigment and no sampled random coordinate.
	uint32_t randomCode{};
	// Optional contact coordinate on an articulated bundle. The fitted
	// parameter is distance on the original unsplit centreline. A companion
	// keeps its own path index and the one-based index of the source.
	float materialCm{};
	uint32_t parent{};
};

class Groom {
public:
	// The wide index buffer is valid up to this scale at the focal plane.
	static constexpr float widePixelsPerCm = 5.f;
	static constexpr float wideErrorPixels = .1f;

	std::vector<Knot> knots;
	std::vector<FibrePath> paths;
	std::shared_ptr<const StrandStudy> study;
	std::vector<uint32_t> links; // one authored guide key per ribbon knot
	void validateLinks() const;
	std::vector<TempleRange> temples;
	std::vector<uint32_t> indices, distant;
	RibbonLayout layout;
	uint32_t ngCurves = 0, nlCurves = 0, rootCurves = 0, companions = 0;
	uint32_t rampCodes = 0, inner = 0, flyaways = 0;
	uint32_t originalKnots = 0, extraKnots = 0, filamentStations = 0;
	// Optional uncompressed ORR2 bytes borrow the caller's cast during load.
	void load( const Mesh& fitted, const void* castBytes = nullptr, std::size_t castSize = 0 );
	// Ordinary NG03 followers only. Loose and NL01 curves keep their own codes.
	static uint32_t densityGroup( uint32_t rank, bool inner );
	// Both buffers reference the same fitted knots. Built once at load.
	void buildIndices();
	// Pack once into the mapped device buffer and return the dye table.
	std::vector<V4> pack( std::span<FibreKnot> buffer ) const;
	// Cross-sectional area per cubic centimetre for skull-fixed hair.
	std::vector<float> crownDensity( bool lengths = false ) const;
};
} // namespace orra
