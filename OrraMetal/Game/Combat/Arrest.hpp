#pragma once
#include "Game/Combat/WallPatch.hpp"
#include "Game/Combat/RecipientKey.hpp"
#include "Game/Combat/Environmental.hpp"
#include "Game/Physics/TravelRead.hpp"
#include "Resources/Generated/ContactYield.hpp"
#include <array>
#include <cmath>
#include <span>
#include <vector>

namespace orra::combat {
// A movement stop owns the one original momentum transfer. A fitted meeting can
// account for part of its lost work without repeating the root change.
enum class ContactLayer : uint8_t { Body, Boot, Fitting, Cloth };
struct ArrestFace {
	using Triangle = std::array<V3, 3>;
	uint32_t feature{};
	uint8_t part{};
	Triangle bind{}, from{}, to{};
	ContactLayer layer{};
};
inline ArrestFace bodyFace( uint8_t part, uint32_t feature, const ArrestFace::Triangle& bind,
							const ArrestFace::Triangle& from, const ArrestFace::Triangle& to ) {
	return { feature, part, bind, from, to, ContactLayer::Body };
}

namespace arrest {
using namespace resources::ContactYield;
inline const Data* backing( physics::Material m ) {
	using M = physics::Material;
	switch ( m ) {
		case M::Wood:
			return &Timber.data;
		case M::Iron:
			return &Metal.data;
		case M::Limestone:
			return &Stone.data;
		case M::Glass:
			return &Pane.data;
		default:
			return nullptr;
	}
}
inline const Data* front( ContactLayer l ) {
	switch ( l ) {
		case ContactLayer::Body:
			return &Body.data;
		case ContactLayer::Fitting:
			return &HardFit.data;
		case ContactLayer::Cloth:
			return &Fold.data;
		case ContactLayer::Boot:
			return &Boot.data;
	}
	return nullptr;
}
inline bool applicable( const Data& v ) {
	return v.compliance > 0 && v.reach > 0 && std::isfinite( v.compliance + v.reach ) && v.returned >= 0 &&
		   v.returned <= 1;
}
inline V3 at( const ArrestFace::Triangle& tri, V3 w ) {
	return tri[0] * w.x + tri[1] * w.y + tri[2] * w.z;
}
struct Sample {
	WallPatch patch{};
	impact::Location site{};
	uint32_t feature{};
	ContactLayer layer{};
	double incoming{}, reaction{}, stored{};
	bool same( const Sample& b ) const {
		return ( feature == b.feature && layer == b.layer && site.part == b.site.part ) ||
			   ( simd_all( patch.pointCm == b.patch.pointCm ) && patch.areaCm2 == b.patch.areaCm2 );
	}
};
struct Paid {
	bool received{};
	void update( const physics::exchange::Batch& b ) {
		received =
			b.rows.size() == 1 && b.payment && b.payment->dissipatedJ > 0 && b.rows.front().impulse.has_value();
	}
};
inline Sample estimate( const ArrestFace& f, const physics::travel::Stop& stop, const Data& wall ) {
	auto p = wallPatch( stop, f.from, f.to );
	if ( !( p.areaCm2 > 0 ) || !std::isfinite( p.areaCm2 ) )
		return {};
	const Data* layer = front( f.layer );
	if ( !layer || !applicable( *layer ) || f.feature == UINT32_MAX )
		return {};
	if ( ( f.layer == ContactLayer::Body && f.part >= anatomy::joints ) ||
		 f.part >= impact::Location::capacity )
		return {};
	const auto normal = impact::unitOr( simd_cross( f.bind[1] - f.bind[0], f.bind[2] - f.bind[0] ), {} );
	const impact::Location site{ at( f.bind, p.weights ), normal, f.part };
	if ( !site.valid() )
		return {};
	// A provisional compliant pair in series. Only the part of the patch
	// newly inside during the paid stop can carry load. Normal reach is a
	// virtual displacement, never a tissue measurement or a second impact.
	const double d = -.01 * simd_dot( at( f.to, p.weights ) - stop.axisPointCm, stop.face.normal );
	const double c = layer->compliance, base = wall.compliance;
	if ( !( d > 0 && std::isfinite( d ) ) )
		return {};
	const double pressure = std::min( { d / ( c + base ), layer->reach / c, wall.reach / base } );
	const double q = .5 * pressure * pressure * p.areaCm2 * 1.e-4;
	const double recovered = q * ( c * layer->returned + base * wall.returned );
	return {
		p,		  site, f.feature, f.layer, q * c * ( 1. - layer->returned ), q * base * ( 1. - wall.returned ),
		recovered };
}
} // namespace arrest
struct ArrestBill {
	double removedJ{}, bodyJ{}, supportJ{}, fittingJ{}, textileJ{}, recoveredJ{}, unassignedJ{}, areaCm2{};
	double charged() const { return bodyJ + supportJ + fittingJ + textileJ + recoveredJ; }
	bool consistent() const {
		return bodyJ >= 0 && supportJ >= 0 && fittingJ >= 0 && textileJ >= 0 && recoveredJ >= 0 &&
			   unassignedJ >= 0 && std::isfinite( removedJ ) &&
			   std::abs( charged() + unassignedJ - removedJ ) < 1.e-9 * ( 1. + removedJ );
	}
	bool loaded() const { return areaCm2 > 0 && charged() > 0 && consistent(); }
	physics::Arrival witness{};
	impact::EnvironmentTransfer transfer{};
	impact::Hit hit( uint64_t serial ) const {
		if ( !serial || !loaded() || !( transfer.recipientJ > 0 && transfer.recipientJ <= bodyJ ) )
			return {};
		return impact::environmentalHit( serial, witness, transfer );
	}
};
class Arrests {
	uint64_t last{};
	uint8_t observed{};
	std::vector<arrest::Sample> points;

public:
	[[nodiscard]] ArrestBill settle( const Registry& world, ArrestBinding who,
									 const physics::travel::Stops& stops, unsigned index,
									 std::span<const ArrestFace> faces ) {
		if ( !who || who != ArrestBinding::read( world, who.recipient ) || !stops.interval ||
			 stops.interval < last || stops.count > stops.axes.size() || index >= stops.count )
			return {};
		if ( last != stops.interval ) {
			observed = 0;
			last = stops.interval;
		}
		const auto& r = stops.axes[index];
		const int axis = wall_fit::axis( r );
		if ( axis < 0 || ( observed & ( 1u << axis ) ) )
			return {};
		observed |= 1u << axis;
		const auto* material = arrest::backing( r.face.material );
		if ( !material || !arrest::applicable( *material ) )
			return {};
		arrest::Paid paid;
		const physics::travel::Frame frame{ last, who.recipient, who.recipient, who.version, r.surface };
		if ( !physics::travel::wall( frame, index + 1, r, paid ) || !paid.received )
			return {};
		ArrestBill bill{};
		bill.removedJ = bill.unassignedJ = r.removedJ;
		points.clear();
		for ( const auto& face : faces ) {
			auto s = arrest::estimate( face, r, *material );
			if ( !( s.incoming > 0 ) )
				continue;
			points.push_back( s );
		}
		// Resolve first exposure deterministically. The same indexed
		// surface submitted twice cannot provide two independent supports.
		std::sort( points.begin(), points.end(), []( const auto& a, const auto& b ) {
			if ( a.patch.crossing != b.patch.crossing )
				return a.patch.crossing < b.patch.crossing;
			if ( a.layer != b.layer )
				return a.layer > b.layer;
			if ( a.site.part != b.site.part )
				return a.site.part < b.site.part;
			return a.feature < b.feature;
		} );
		size_t n = 0;
		// Aggregate by engaged part before selecting the mark. Splitting
		// one large triangle must not give another part the entire event.
		// Keep a real fitted feature as the anchor for each candidate.
		struct PartBudget {
			const arrest::Sample* anchor = nullptr;
			double lossJ = 0, areaCm2 = 0;
		};
		std::array<PartBudget, anatomy::joints> parts{};
		for ( size_t i = 0; i < points.size(); ++i ) {
			const auto& p = points[i];
			if ( std::any_of( points.begin(), points.begin() + n,
							  [&]( const auto& a ) { return p.same( a ); } ) )
				continue;
			auto& s = points[n++];
			s = p;
			bill.areaCm2 += s.patch.areaCm2;
			bill.supportJ += s.reaction;
			bill.recoveredJ += s.stored;
			switch ( s.layer ) {
				case ContactLayer::Body: {
					auto& part = parts[s.site.part];
					if ( !part.anchor || s.incoming > part.anchor->incoming )
						part.anchor = &s;
					part.lossJ += s.incoming;
					part.areaCm2 += s.patch.areaCm2;
					bill.bodyJ += s.incoming;
					break;
				}
				case ContactLayer::Cloth:
					bill.textileJ += s.incoming;
					break;
				default:
					bill.fittingJ += s.incoming;
					break;
			}
		}
		const double total = bill.charged();
		if ( !( total > 0 && std::isfinite( total ) ) )
			return bill;
		const double scale = std::min( 1., r.removedJ / total );
		bill.bodyJ *= scale;
		bill.supportJ *= scale;
		bill.fittingJ *= scale;
		bill.textileJ *= scale;
		bill.recoveredJ *= scale;
		bill.unassignedJ = std::max( 0., r.removedJ - bill.charged() );
		const auto& selected = *std::max_element(
			parts.begin(), parts.end(), []( const auto& a, const auto& b ) { return a.lossJ < b.lossJ; } );
		const auto* primary = selected.anchor;
		if ( !primary )
			return bill;
		// The other parts, equipment and wall retain separate budgets.
		const auto area = selected.areaCm2, body = selected.lossJ;
		auto& a = bill.witness;
		a.instance = who.recipient;
		a.source = r.surface;
		a.serial = stops.interval;
		a.site = uint64_t( primary->feature ) + 1;
		auto& q = bill.transfer;
		q.accepted = q.appliedToRecipient = q.fitted = true;
		q.material = r.face.material;
		q.patchAreaCm2 = float( area );
		q.site = primary->site;
		q.dissipatedJ = bill.charged() - bill.recoveredJ;
		q.recipientJ = body * scale;
		q.contact = {
			primary->patch.pointCm, r.face.normal, -r.relativeBeforeMps, {}, float( primary->patch.crossing ) };
		q.impulseNs = r.face.normal * float( r.normalNs );
		return bill;
	}
};
} // namespace orra::combat
