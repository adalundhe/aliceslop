#include "Game/Environment/Paviors.hpp"
#include "Game/Environment/BuildingSkin.hpp"
#include <array>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <map>
#include <stdexcept>
#include <vector>
using namespace orra;
namespace f = orra::fabrication;
namespace c = orra::street::course;
namespace {
struct Mean {
	double sum{};
	unsigned n{};
	void observe( float s ) {
		sum += s;
		++n;
	}
	double average() const {
		if ( !n )
			throw std::runtime_error( "Empty material sample" );
		return sum / n;
	}
};
void need( bool ok, const char* msg ) {
	if ( !ok )
		throw std::runtime_error( msg );
}
// Compare the physical cut with the untrimmed blank at the same point.
// Damage stays at the original address. Opening a shoulder may expose
// bedding. Moving a face over an existing gap must never hide it.
struct ShapeSurvey {
	unsigned protectedCuts{}, opened{}, clipped{}, sunk{}, raised{}, repaired{};
	Mean carried;
	void probe( V2 p, c::Stone cut, const f::Lot& layer ) {
		const auto raw = c::blank( p );
		need( cut.address.first == raw.address.first && cut.address.second == raw.address.second &&
				  cut.id == raw.id && cut.grain == raw.grain && cut.kind == raw.kind && cut.swap == raw.swap,
			  "Changed course address while dressing" );
		const auto first = raw.boundary.distanceCm, last = cut.boundary.distanceCm;
		const float delta = cut.liftCm - raw.liftCm;
		const auto intact = [&]() {
			need( first == last && delta == 0.f && cut.joint == raw.joint, "Cut escaped quarry stock" );
			++protectedCuts;
		};
		if ( cut.kind != c::Setts || cut.edge >= 383.f || f::missing( raw ) )
			return intact();
		const auto order = f::contract( f::placement( p, raw ), raw );
		const auto m = order.stock;
		if ( m == f::Asphalt || m == f::Macadam || m == f::WoodBlock || m == f::TarBlock ||
			 m == f::Engineering )
			return intact();
		need( last <= first + .00001f && ( !f::bedding( raw ) || f::bedding( cut ) ),
			  "Dressing closed a joint" );
		if ( order.repair )
			++repaired;
		if ( first - last > .4f )
			++clipped;
		if ( !f::bedding( raw ) && f::bedding( cut ) ) {
			need( layer.stock == f::Pointing || layer.stock == f::Sand,
				  "Revealed shoulder not assigned to bedding" );
			carried.observe( layer.dustMm );
			++opened;
		}
		if ( !f::bedding( cut ) ) {
			sunk += delta < -.25f;
			raised += delta > .25f;
		}
	}
	void report() const {
		need( raised > 0 && sunk > 0 && clipped > 0 && opened > 0 && protectedCuts > 0 && repaired > 0,
			  "Insufficient shape witnesses" );
		need( carried.average() > 0.f, "Exposed contacts have no ground material" );
		std::printf( "Stone cuts above 4 mm %u, protected %u, raised %u, sunk %u, renewed %u, openings %u with "
					 "%.5g mm of cover\n",
					 clipped, protectedCuts, raised, sunk, repaired, opened, carried.average() );
	}
};

struct LayerKey {
	uint32_t fines;
	uint32_t stock;
};
} // namespace
int main() {
	ShapeSurvey shapes;
	// The same placement must resolve identically from a future
	// visit. Paired sampling includes changed liquid contact groups,
	// recently opened bedding and both signs of a page seam.
	std::map<uint64_t, LayerKey> seen;
	std::array<unsigned, 32> suppliers{}, fines{};
	Mean cut, rim, joint, through, polished, bankWear;
	unsigned boundCount = 0, broken = 0, renewed = 0, exposures = 0, changedWithin = 0;
	double withdrawn = 0, settled = 0, reference = 0;
	unsigned mismatch = 0, cracks = 0, noCrack = 0, testedEdges = 0, boundChecked = 0;
	unsigned profiles[4] = {};
	double fillLow = 0, fillHigh = 0;
	double maxDust = 0;
	for ( int y = -2; y <= 2; ++y )
		for ( int x = -2; x <= 3; ++x ) {
			const V2 origin = { float( x * 5000 ), float( y * 5000 ) };
			for ( int i = -72; i <= 72; ++i )
				for ( int j = -56; j <= 56; ++j ) {
					const V2 p = origin + V2{ float( i ) * 13.25f + .375f, float( j ) * 8.9375f - .1875f };
					const auto s = c::at( p );
					const auto q = f::lot( p, s );
					shapes.probe( p, s, q );
					const auto sec = f::paving( p );
					const auto base = f::paving( p );
					const bool blank = q.stock == f::Sand || q.stock == f::Pointing;
					const auto tag = uint64_t( s.address.first ) |
									 ( uint64_t( s.address.second | ( blank ? 0x20000000u : 0u ) ) << 32 );
					need( sec.body.id == tag && sec.deposit.id == ( tag | ( uint64_t( 0x40000000u ) << 32 ) ),
						  "Layer tag" );
					need( sec.body.id == base.body.id && sec.deposit.material == base.deposit.material &&
							  sec.body.material == resources::Fabric::all.at( q.stock ).uuid &&
							  sec.deposit.material == resources::Fabric::all.at( q.fines ).uuid,
						  "Layer identity" );
					need( std::isfinite( q.dustMm ) && q.dustMm >= 0 && q.dustMm < 4 &&
							  std::abs( sec.deposit.thicknessM * 1000.f - q.dustMm ) < 1.e-5f,
						  "Initial dust load" );
					++profiles[s.kind];
					maxDust = std::max( maxDust, double( q.dustMm ) );
					const auto xcut = f::fracture( s );
					const float margin = f::beddingMarginCm( s );
					need( std::isfinite( margin ) && std::isfinite( xcut.distanceCm ),
						  "Unmeasurable signed edge" );
					if ( xcut.valid ) {
						if ( std::abs( xcut.distanceCm ) > 2.e-5f )
							need( ( xcut.distanceCm < 0.f ) == ( s.fracture > f::openCut() ),
								  "Wrong fracture lip" );
						cracks += xcut.distanceCm < 0;
					} else {
						++noCrack;
						need( !( s.fracture > f::openCut() ), "Unreported split" );
					}
					const bool uncut = q.stock == f::Macadam || q.stock == f::Asphalt;
					const bool soil =
						!uncut && ( f::missing( s ) || margin < 0.f || s.fracture > f::openCut() );
					need( soil == blank, "Joint changed after classification" );
					++testedEdges;
					if ( s.kind != c::Setts ) {
						need( street::surface( p ) == c::height( street::profile( p ).heightCm, s.liftCm ),
							  "Changed protected course" );
						continue;
					}
					need( f::continuous( f::placement( p, s ) ) == uncut, "Stock and body disagree" );
					if ( uncut ) {
						++boundChecked;
						need( street::surface( p ) == c::continuous( street::profile( p ).heightCm, p ),
							  "Bound joint" );
					} else {
						const auto pack =
							f::packing( p, s, c::wear( s ), f::missing( s ), c::tracks( p ).contact );
						fillLow = std::min( fillLow, double( pack.bedCm ) );
						fillHigh = std::max( fillHigh, double( pack.bedCm ) );
						need( pack.looseMm >= 0 && q.dustMm >= pack.looseMm, "Unfunded dressing" );
						if ( f::missing( s ) || ( c::margin( s ).fill == 0.f && s.fracture < .24f ) )
							need( pack.bedCm == 0, "Regraded an unfilled top" );
					}
					const auto [it, first] = seen.emplace( tag, LayerKey{ q.fines, q.stock } );
					if ( !first && ( it->second.fines != q.fines || it->second.stock != q.stock ) )
						++mismatch;
					++suppliers.at( q.stock );
					++fines.at( q.fines );
					need( q.years >= 0 && q.polishing >= 0 && q.polishing <= 1 && q.distress >= 0 &&
							  q.distress <= 1,
						  "Surface history bounds" );
					if ( q.stock == f::Asphalt || q.stock == f::Macadam ) {
						++boundCount;
						continue;
					}
					if ( f::missing( s ) ) {
						need( q.stock == f::Sand && q.distress == 1.f && !q.polishing, "Exposed socket" );
						++exposures;
						continue;
					}
					if ( q.patch > .5f )
						++renewed;
					if ( c::wear( s ).broken > .5f )
						++broken;
					if ( blank ) {
						joint.observe( q.dustMm );
						continue;
					}
					const auto r = c::tracks( p );
					if ( r.contact > .6f && std::abs( r.lateralCm ) < 2.1f ) {
						cut.observe( q.dustMm );
						polished.observe( q.polishing );
					}
					if ( r.shoulder > .55f && r.contact < .05f ) {
						rim.observe( q.dustMm );
						bankWear.observe( q.polishing );
					}
					if ( r.contact < .15f && r.shoulder < .15f )
						through.observe( q.dustMm );
					const auto alternate = f::lot( p + V2{ .5f, .25f }, s );
					changedWithin += std::abs( q.dustMm - alternate.dustMm ) > .002f;
					reference += q.dustMm;
					withdrawn += r.contact * q.dustMm;
					settled += r.shoulder * q.dustMm;
				}
		}
	std::printf( "Signed cuts %u, open %u, blind %u, protected %u, bound %u, extra bed cm %.6g..%.6g, max "
				 "deposit mm %.7g\n",
				 testedEdges, cracks, noCrack, profiles[1] + profiles[2] + profiles[3], boundChecked, fillLow,
				 fillHigh, maxDust );
	need( cracks && noCrack && boundChecked && profiles[1] && profiles[2] && profiles[3] && fillLow < -.05 &&
			  fillHigh > .05,
		  "Shape controls" );
	auto count = []( const auto& table ) {
		return std::count_if( table.begin(), table.end(), []( auto v ) { return v != 0; } );
	};
	std::printf( "Support addresses %zu, mixtures %ld bodies %ld, socket %u, fractured %u, repair %u, bound "
				 "%u, varies within %u, layer conflicts %u\n",
				 seen.size(), long( count( fines ) ), long( count( suppliers ) ), exposures, broken, renewed,
				 boundCount, changedWithin, mismatch );
	std::printf( "Mean initial mm centre %.5g bank %.5g joint %.5g field %.5g, polish centre %.5g bank %.5g. "
				 "Load-weighted contact %.6g shoulder %.6g\n",
				 cut.average(), rim.average(), joint.average(), through.average(), polished.average(),
				 bankWear.average(), withdrawn / reference, settled / reference );
	shapes.report();
	need( !mismatch && seen.size() > 10000, "Each physical layer retains one material" );
	need( exposures && broken && renewed && boundCount && changedWithin && count( fines ) >= 6 &&
			  count( suppliers ) >= 8,
		  "Coverage" );
	need( rim.average() > cut.average() && polished.average() > bankWear.average(),
		  "Weathering follows the actual rut" );
	need( joint.average() > through.average(), "Recess retention" );
	for ( int i = -255; i <= 255; ++i ) {
		const auto x = float( i ) * 32.f;
		const auto l = f::silt( { x - .0009765625f, float( i ) }, 1.f / 32.f, 1821829u );
		const auto r = f::silt( { x + .0009765625f, float( i ) }, 1.f / 32.f, 1821829u );
		need( std::abs( r - l ) < .00001f, "Fallout continuity" );
	}
}
