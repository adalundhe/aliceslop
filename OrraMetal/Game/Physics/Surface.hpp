#pragma once
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/Matter.hpp"
#include "Game/Physics/RigidSolver.hpp"
#include "Game/Physics/SurfaceFrame.h"
#include "Game/Physics/SurfaceLens.hpp"
#include "Game/Physics/SurfacePacking.hpp"
#include "Game/Physics/StreetFace.hpp"
#include "Game/Physics/Settlement.hpp"
#include "Resources/Generated/Surface.hpp"
#include <optional>
#include <climits>
#include <tuple>
#include <vector>

namespace orra::physics::surface {
using Finish = resources::Surface::Data;
using FinishResource = Resource<Finish>;
// Numeric material slots are local lookup keys. Authoring order and equal
// spelling across unrelated collections must never determine the join.
inline constexpr auto finishes = []() {
	std::array<const FinishResource*, unsigned( Material::Count )> slots{};
	for ( const auto& record : resources::Surface::all ) {
		const auto& f = record.data;
		const auto* matter = resources::Matter::find( f.substance );
		auto ratio = []( float value ) { return value >= 0 && value <= 4; };
		if ( !record.uuid || !matter || slots[matter->data.materialSlot] ||
			 !( f.skinUm > 0 && f.skinUm <= 1.e4f && f.wearM3PerJ > 0 && f.wearM3PerJ <= 1.f && f.crushPa > 0 &&
				f.crushPa <= 1.e12f && f.scourJm2 > 0 && f.scourJm2 <= 1.e10f && f.dustLimitKgM2 > 0 &&
				f.dustLimitKgM2 <= 100.f && ratio( f.wetGripRatio ) && ratio( f.wornGripRatio ) &&
				ratio( f.dryDustGripRatio ) && ratio( f.wetDustGripRatio ) ) )
			throw std::invalid_argument( "Invalid surface material linkage or response" );
		slots[matter->data.materialSlot] = &record;
	}
	return slots;
}();
inline constexpr const FinishResource* finish( Material material ) {
	return material < Material::Count ? finishes[unsigned( material )] : nullptr;
}

struct Site {
	uint64_t receiver{};
	Material material{};
	V3 pointCm{}, normal{}; // Both fixed to the receiver
	float radiusCm{}, toleranceCm{};
	float areaM2() const { return std::numbers::pi_v<float> * .0001f * radiusCm * radiusCm; }
};
// Solver events supply local pressure centroids. Resolve each onto the
// nearest face, including the backs of thin objects. A sphere retains
// its material orientation even when its collision hull is invariant.
inline Site localSite( uint64_t receiver, Material material, Shape shape, V3 p, V3 outward = {} ) {
	const V3 half = shape.halfCm;
	if ( !receiver || !rigid::bounded( p, 5.e5f ) || !rigid::bounded( half, 2.e5f ) ||
		 !( simd_reduce_min( half ) >= .005f ) )
		return {};
	if ( shape.kind == Geometry::Sphere ) {
		if ( !simd_all( half == half.x ) )
			return {};
		const V3 direction = simd_length_squared( p ) > 1.e-12f ? p : outward;
		if ( !( simd_length_squared( direction ) > 1.e-12f ) )
			return {};
		V3 n = simd_normalize( direction );
		float r = std::min( 2.f, .5f * half.x );
		return { receiver, material, n * half.x, n, r, .25f * r + r * r / half.x };
	}
	if ( shape.kind != Geometry::Box )
		return {};
	const auto face = boxFace( half, p, outward );
	const int k = face.axis;
	const float sign = face.sign;
	const V3 normal = face.normal();
	p = simd_clamp( p, -half, half );
	p[k] = sign * half[k];
	const float r = std::min( { 2.f, float( half[( k + 1 ) % 3] ), float( half[( k + 2 ) % 3] ) } );
	return { receiver, material, p, normal, r, std::min( .4f * r, .5f * half[k] ) };
}
inline Site site( uint64_t receiver, Material material, const rigid::Frame& frame, V3 pointCm, V3 outward ) {
	if ( frame.halfSpineCm ) {
		const V3 p = frame.local( pointCm - frame.centre );
		const V3 centre = { 0, 0, std::clamp( p.z, -frame.halfSpineCm, frame.halfSpineCm ) };
		auto s = localSite( receiver, material, { Geometry::Sphere, V3{} + frame.half.x }, p - centre,
							frame.local( outward ) );
		if ( s.receiver )
			s.pointCm += centre;
		return s;
	}
	return localSite( receiver, material, { frame.sphere ? Geometry::Sphere : Geometry::Box, frame.half },
					  frame.local( pointCm - frame.centre ), frame.local( outward ) );
}
inline rigid::Frame orientedFrame( V3 centre, Shape shape, V4 rotation ) {
	return { centre, shape.halfCm, simd_matrix3x3( simd_quaternion( rotation ) ),
			 shape.kind == Geometry::Sphere };
}

// One rigid chart owns work, matter and friction. A carved render shell
// can expose a different point in the same member-local centimetres.
struct Anchor {
	enum class Kind : uint8_t { Invalid, Native, Hidden, Shell };
	V4 pointRadiusCm{};
	std::array<float, 3> direction{};
	Kind kind{};
	static Anchor native() { return { {}, {}, Kind::Native }; }
	static Anchor hidden() { return { {}, {}, Kind::Hidden }; }
	static Anchor shell( V3 p, V3 n, float r ) {
		return { simd_make_float4( p, r ), { n.x, n.y, n.z }, Kind::Shell };
	}
	V3 normal() const { return V3{ direction[0], direction[1], direction[2] }; }
	bool valid( const Site& site ) const {
		if ( kind == Kind::Native || kind == Kind::Hidden )
			return true;
		return kind == Kind::Shell && pointRadiusCm.w > 0.f && pointRadiusCm.w <= site.radiusCm &&
			   rigid::bounded( pointRadiusCm.xyz, 5.e5f ) && simd_dot( normal(), site.normal ) > 0.f &&
			   std::abs( simd_length_squared( normal() ) - 1.f ) < .0005f;
	}
};
static_assert( sizeof( Anchor ) == 32 );
using Project = Anchor ( * )( uint64_t, const Site& );

struct Contact {
	Site site;
	float normalWorkJ{}, slidingJ{}, depositKg{}; // depositKg is pre-captured loose dust.
	Climate climate{};
	std::optional<Parcel> arrival{};
	bool reserveLift{};
};
struct Reply {
	Status status = Status::Unchanged;
	double retainedKg{}, rejectedKg{}, scouredKg{};
	bool changed{};
	Receipt parcel{};
	double carriedHeatJ{}, cooledJ{}, detachmentJ{}, liftJ{};
	unsigned refused{};
};
struct Sample {
	float gripRatio = 1, coverage{}, wear{}, compression{};
};
struct Key {
	uint64_t receiver;
	int u, v;
	unsigned face;
	auto operator<=>( const Key& ) const = default;
};
inline Key key( const Site& s ) {
	const int k = major( s.normal );
	return { s.receiver, int( roundf( s.pointCm[( k + 1 ) % 3] / s.radiusCm ) ),
			 int( roundf( s.pointCm[( k + 2 ) % 3] / s.radiusCm ) ),
			 unsigned( k ) * 2 + unsigned( s.normal[k] < 0 ) };
}
// Long-lived charts only store the three useful lanes of a local
// vector. Use the rigid support cache's lossless float triplets. Expand
// to a SIMD Site for arithmetic and keep the public effect unchanged.
struct Patch {
	uint64_t receiver;
	Material material;
	float radiusCm;
	rigid::Support::Triplet pointCm, normal;
	float toleranceCm;
	float wear{}, compression{};
	settled::Mixture grains{};
	Anchor anchor = Anchor::native();
	explicit Patch( Site s = {} )
		: receiver( s.receiver ), material( s.material ), radiusCm( s.radiusCm ), pointCm( s.pointCm ),
		  normal( s.normal ), toleranceCm( s.toleranceCm ) {}
	Site site() const {
		return { receiver, material, pointCm.vector(), normal.vector(), radiusCm, toleranceCm };
	}
};
using Coating = Instance<Finish, Patch>;
static_assert( sizeof( Coating ) <= 240 );
class Change {
	friend class Ledger;
	uint64_t revision{}, before{};
	std::optional<Coating> next;
	Reply reply;
	struct Lifting {
		settled::Offers offers;
		double normalJ, slidingJ, coolingJ;
		Climate climate;
	};
	std::optional<Lifting> lifting;
};
using Outcome = fx::Result<Change, Status>;

class Ledger {
public:
	// Slot zero is valid. The page directory and all slot ordinals are
	// private to this copy. Keys, read effects and hashes are independent
	// of insertion history and memory layout.
	static constexpr unsigned capacity = 1u << 16;

private:
	static constexpr unsigned width = 64, maxLeaves = 2 * capacity / width;
	struct Leaf {
		std::array<uint16_t, width> slots{};
		unsigned used = 0;
	};
	struct Cursor {
		unsigned page, offset;
	};
	// Slot reservation does not touch or initialize dormant rows. Only
	// sparse leaves and their small ordinal directory move on insertion.
	std::vector<Coating> slots;
	std::vector<Leaf> leaves;
	std::vector<uint16_t> pages;
	uint64_t revision = 0, hash = 0;
	bool offering = false;
	const Leaf& leaf( unsigned i ) const { return leaves[pages[i]]; }
	const Coating& at( Cursor c ) const { return slots[leaf( c.page ).slots[c.offset]]; }
	void advance( Cursor& c ) const {
		if ( ++c.offset == leaf( c.page ).used )
			c = { c.page + 1, 0 };
	}
	Cursor lower( Key k ) const {
		const auto first = pages.begin();
		const auto page = std::lower_bound( first, pages.end(), k, [&]( uint16_t i, Key target ) {
			const auto& p = leaves[i];
			return key( slots[p.slots[p.used - 1]].state.site() ) < target;
		} );
		if ( page == pages.end() )
			return { unsigned( pages.size() ), 0 };
		const auto& p = leaves[*page];
		const auto start = p.slots.begin();
		const auto i = std::lower_bound( start, start + p.used, k, [&]( uint16_t j, Key target ) {
			return key( slots[j].state.site() ) < target;
		} );
		return { unsigned( page - first ), unsigned( i - start ) };
	}
	const Coating* find( Key k, Cursor c ) const {
		return c.page < pages.size() && key( at( c ).state.site() ) == k ? &at( c ) : nullptr;
	}
	void insert( Cursor c, const Coating& value ) {
		if ( slots.size() >= capacity )
			throw std::logic_error( "Unreserved surface insertion" );
		if ( pages.empty() ) {
			pages.push_back( 0 );
			leaves.emplace_back();
		} else if ( c.page == pages.size() ) {
			--c.page;
			c.offset = leaf( c.page ).used;
		}
		if ( leaf( c.page ).used == width ) {
			// Split at half occupancy. Every leaf after the first split
			// therefore holds at least 32 records, including both ends.
			constexpr unsigned half = width / 2;
			auto& old = leaves[pages[c.page]];
			const auto right = uint16_t( leaves.size() );
			auto& next = leaves.emplace_back();
			std::copy_n( old.slots.begin() + half, half, next.slots.begin() );
			old.used = next.used = half;
			pages.insert( pages.begin() + c.page + 1, right );
			if ( c.offset >= half ) {
				++c.page;
				c.offset -= half;
			}
		}
		auto& p = leaves[pages[c.page]];
		const auto end = p.slots.begin() + p.used;
		std::move_backward( p.slots.begin() + c.offset, end, end + 1 );
		p.slots[c.offset] = uint16_t( slots.size() );
		++p.used;
		slots.push_back( value );
	}

	static uint64_t fingerprint( const Coating& record ) {
		uint64_t h = 14695981039346656037ull;
		auto add = [&]( uint64_t v ) { h = ( h ^ v ) * 1099511628211ull; };
		for ( auto v : record.base->uuid.bytes )
			add( v );
		const auto& p = record.state;
		const auto s = p.site();
		add( s.receiver );
		auto number = [&]( float f ) { add( std::bit_cast<uint32_t>( f == 0 ? 0.f : f ) ); };
		for ( int k = 0; k < 3; k++ ) {
			number( s.pointCm[k] );
			number( s.normal[k] );
		}
		number( s.radiusCm );
		number( s.toleranceCm );
		if ( p.anchor.kind != Anchor::Kind::Native ) {
			add( uint64_t( p.anchor.kind ) );
			if ( p.anchor.kind == Anchor::Kind::Shell ) {
				for ( unsigned i = 0; i < 4; ++i )
					number( p.anchor.pointRadiusCm[i] );
				for ( auto v : p.anchor.direction )
					number( v );
			}
		}
		number( p.wear );
		number( p.compression );
		if ( p.grains.kg() == 0. )
			number( 0 );
		else {
			for ( unsigned j = 0; j < settled::count; ++j ) {
				const auto& b = p.grains.bins[j];
				if ( !b.kg )
					continue;
				for ( auto byte : resources::Settlement::all[j].uuid.bytes )
					add( byte );
				add( std::bit_cast<uint64_t>( b.kg ) );
				add( std::bit_cast<uint64_t>( b.heatJ ) );
				number( b.radiusM );
			}
			if ( p.grains.heat() > 0. ) {
				add( p.grains.step );
				number( p.grains.wetness );
				number( p.grains.airC );
			}
		}
		return h;
	}
	static bool valid( const Site& s ) {
		return s.receiver && s.radiusCm >= .0025f && s.radiusCm <= 2.f && s.toleranceCm > 0 &&
			   s.toleranceCm <= 2.f && rigid::bounded( s.pointCm, 5.e5f ) &&
			   std::abs( simd_length_squared( s.normal ) - 1.f ) < .0005f;
	}
	static float coverage( const Coating& record ) {
		const auto& p = record.state;
		return std::min( 1.f,
						 float( p.grains.kg() / ( p.site().areaM2() * record.base->data.dustLimitKgM2 ) ) );
	}

public:
	Ledger() {
		slots.reserve( capacity );
		pages.reserve( maxLeaves );
		leaves.reserve( maxLeaves );
	}
	Ledger( const Ledger& before ) : Ledger() { *this = before; }
	Ledger& operator=( const Ledger& before ) {
		if ( this != &before ) {
			slots.assign( before.slots.begin(), before.slots.end() );
			pages.assign( before.pages.begin(), before.pages.end() );
			leaves.assign( before.leaves.begin(), before.leaves.end() );
			revision = before.revision;
			hash = before.hash;
			offering = false;
		}
		return *this;
	}
	unsigned size() const { return unsigned( slots.size() ); }
	size_t occupiedBytes() const {
		return slots.size() * sizeof( Coating ) + pages.size() * sizeof( uint16_t ) +
			   leaves.size() * sizeof( Leaf );
	}
	size_t reservedBytes() const {
		return slots.capacity() * sizeof( Coating ) + pages.capacity() * sizeof( uint16_t ) +
			   leaves.capacity() * sizeof( Leaf );
	}
	uint64_t digest() const { return hash; }
	Sample sample( const Site& s, float wet01, float snow01 ) const {
		if ( !valid( s ) )
			return {};
		return sampleChart( size() ? key( s ) : Key{}, s.material, wet01, snow01 );
	}
	Sample sampleChart( const Key& k, Material material, float wet01, float snow01 ) const {
		const auto* base = finish( material );
		if ( !base )
			return {};
		Sample result;
		if ( const auto* record = find( k, lower( k ) ); record && record->base == base ) {
			const auto& p = record->state;
			result.coverage = coverage( *record );
			result.wear = p.wear;
			result.compression = p.compression;
		}
		const auto& f = base->data;
		const float wet = std::clamp( wet01, 0.f, 1.f );
		const float loose = std::lerp( f.dryDustGripRatio, f.wetDustGripRatio, wet );
		const float exposed = std::lerp( 1.f, f.wetGripRatio, wet ) *
							  std::lerp( 1.f, f.wornGripRatio, result.wear + result.compression ) *
							  std::lerp( 1.f, loose, result.coverage );
		result.gripRatio = std::lerp( exposed, 1.f, std::clamp( snow01, 0.f, 1.f ) );
		return result;
	}

private:
	friend struct Layer;
	static void skin( Patch& p, const Finish& f, double normalJ, double slidingJ ) {
		const float area = p.site().areaM2();
		// Normal and sliding work share only the available skin. No time
		// multiplier, recurring support load or post-solve friction impulse.
		const double volume = double( area ) * f.skinUm * 1.e-6;
		const double abrasion = slidingJ * f.wearM3PerJ;
		const double crush = normalJ / f.crushPa;
		const double remaining = std::max( 0., 1. - p.wear - p.compression );
		const double scale =
			( abrasion + crush > volume * remaining ) ? remaining / ( abrasion + crush ) : 1. / volume;
		p.wear = std::min( 1.f - p.compression, float( p.wear + abrasion * scale ) );
		p.compression = std::min( 1.f - p.wear, float( p.compression + crush * scale ) );
	}
	Outcome preview( const Contact& c, Project project = nullptr ) const {
		const auto& s = c.site;
		if ( !valid( s ) || !c.climate.valid() ||
			 ( c.arrival && ( c.normalWorkJ || c.slidingJ || c.depositKg || c.reserveLift ) ) ||
			 ( c.reserveLift && c.depositKg ) ||
			 !( c.normalWorkJ >= 0 && c.slidingJ >= 0 && c.depositKg >= 0 ) ||
			 !std::isfinite( c.normalWorkJ + c.slidingJ + c.depositKg ) )
			return Outcome::failure( Status::Invalid );
		const auto* base = finish( s.material );
		if ( !base )
			return Outcome::failure( Status::Unsupported );
		Change change;
		change.revision = revision;
		change.before = hash;
		if ( !c.arrival && c.normalWorkJ == 0 && c.slidingJ == 0 && c.depositKg == 0 )
			return Outcome::success( change );
		const auto k = key( s );
		const auto* prior = find( k, lower( k ) );
		if ( prior && prior->base != base )
			return Outcome::failure( Status::Invalid );
		const auto& f = base->data;
		const Patch old = prior ? prior->state : Patch{ s };
		Patch p = old;
		const float area = p.site().areaM2();
		auto& reply = change.reply;
		const double limit = area * f.dustLimitKgM2;
		if ( c.arrival ) {
			reply.parcel = p.grains.land( *c.arrival, c.climate, limit );
			reply.status = reply.parcel.status;
			reply.retainedKg = reply.parcel.retainedKg;
			reply.rejectedKg = reply.parcel.rejectedKg;
			reply.cooledJ = reply.parcel.cooledJ;
			reply.changed = reply.retainedKg > 0.;
		} else if ( c.reserveLift && c.slidingJ > 0 && p.grains.kg() > 0. ) {
			if ( c.climate.step < p.grains.step )
				return Outcome::failure( Status::Invalid );
			const double cooling = p.grains.cool( c.climate );
			auto offers = settled::lifted( p.grains, c.slidingJ, area * f.scourJm2, c.climate );
			for ( unsigned n = 0; n < offers.used; ++n ) {
				auto& offer = offers.items[n];
				offer.receiver = p.receiver;
				offer.localCm = p.pointCm.vector();
				offer.normal = p.normal.vector();
			}
			change.lifting.emplace( Change::Lifting{ offers, c.normalWorkJ, c.slidingJ, cooling, c.climate } );
		} else {
			skin( p, f, c.normalWorkJ, c.slidingJ );
			// A direct transfer of pre-captured dust accounts for all removed
			// material in the reply. Moving carriers require reserved lift.
			auto& dust = p.grains.bins[settled::index( FieldKind::Dust )];
			if ( !c.reserveLift && dust.kg > 0 && c.slidingJ > 0 ) {
				const float fraction = std::exp( -c.slidingJ / ( area * f.scourJm2 ) );
				const double prior = dust.kg;
				reply.carriedHeatJ = dust.heatJ * ( 1. - fraction );
				dust.kg *= fraction;
				dust.heatJ *= fraction;
				reply.scouredKg = prior - dust.kg;
				if ( !dust.kg )
					dust = {};
			}
			if ( c.depositKg > 0 ) {
				const auto result =
					p.grains.land( { FieldKind::Dust, c.depositKg, 0., settled::referenceM( FieldKind::Dust ) },
								   c.climate, limit );
				reply.retainedKg = result.retainedKg;
				reply.rejectedKg = result.rejectedKg;
				reply.cooledJ = result.cooledJ;
			}
			reply.changed =
				p.wear != old.wear || p.compression != old.compression || !( p.grains == old.grains );
			const bool transferred = reply.retainedKg > 0 || reply.scouredKg > 0;
			reply.status = reply.rejectedKg > 0			  ? Status::Partial
						   : reply.changed || transferred ? Status::Applied
														  : Status::Unchanged;
		}
		if ( reply.changed || change.lifting ) {
			// A fast deflection, invalid transfer or exhausted local capacity
			// requires no new address, even at the district ledger limit.
			if ( !prior && size() == capacity )
				return Outcome::failure( c.arrival ? Status::Capacity : Status::Full );
			if ( !prior && project ) {
				p.anchor = project( s.receiver, s );
				if ( !p.anchor.valid( s ) )
					return Outcome::failure( Status::Invalid );
			}
			change.next.emplace( base, p );
		}
		return Outcome::success( change );
	}

public:
	[[nodiscard]] Reply commit( const Change& change ) {
		return commit( change, []( const Lift& ) { return false; } );
	}
	template <class Emit> [[nodiscard]] Reply commit( const Change& change, Emit&& emit ) {
		auto reply = change.reply;
		if ( offering || change.revision != revision || change.before != hash ) {
			Reply stale{ Status::Stale, 0, reply.retainedKg + reply.rejectedKg };
			stale.parcel = { Status::Stale, 0, stale.rejectedKg, 0,
							 reply.parcel.retainedHeatJ + reply.parcel.rejectedHeatJ };
			return stale;
		}
		if ( !change.next ) {
			if ( reply.retainedKg > 0 || reply.scouredKg > 0 )
				++revision;
			return reply;
		}
		auto record = *change.next;
		const auto k = key( record.state.site() );
		// A snapshot restored in a different insertion order can share the
		// same digest. A private slot address must never cross this boundary.
		const auto i = lower( k );
		const auto* prior = find( k, i );
		if ( change.lifting ) {
			// A receiver can reserve capacity while the ledger remains read-only.
			// A recursive delivery cannot claim these same packets again.
			struct Reservation {
				bool& active;
				~Reservation() { active = false; }
			} reservation{ offering };
			offering = true;
			const auto& pending = *change.lifting;
			auto& p = record.state;
			const auto& old = at( i ).state;
			for ( unsigned n = 0; n < pending.offers.used; ++n ) {
				const auto& offered = pending.offers.items[n];
				if ( !emit( offered ) ) {
					++reply.refused;
					continue;
				}
				auto& bin = p.grains.bins[settled::index( offered.kind )];
				bin.kg -= offered.kg;
				bin.heatJ -= offered.heatJ;
				if ( !( bin.kg > 0. ) )
					bin = {};
				reply.scouredKg += offered.kg;
				reply.carriedHeatJ += offered.heatJ;
				reply.detachmentJ += offered.detachmentJ;
				reply.liftJ += offered.workJ;
			}
			if ( reply.scouredKg > 0. ) {
				p.grains.stamp( pending.climate );
				reply.cooledJ = pending.coolingJ;
			} else
				p.grains = old.grains;
			// Only the part left after accepted attachment and launch work
			// can abrade this receiver. A denied packet stays on the surface.
			skin( p, record.base->data, pending.normalJ,
				  std::max( 0., pending.slidingJ - reply.detachmentJ - reply.liftJ ) );
			reply.changed = p.wear != old.wear || p.compression != old.compression || reply.scouredKg > 0.;
			reply.status = reply.refused   ? Status::Partial
						   : reply.changed ? Status::Applied
										   : Status::Unchanged;
			if ( !reply.changed )
				return reply;
		}
		if ( !prior )
			insert( i, record );
		else {
			hash ^= fingerprint( *prior );
			slots[leaf( i.page ).slots[i.offset]] = record;
		}
		hash ^= fingerprint( record );
		++revision;
		return reply;
	}
	void receivers( auto accept ) const {
		for ( Cursor i{}; i.page < pages.size(); ) {
			const auto id = at( i ).state.receiver;
			accept( id );
			// Jump an entire member even when many local patches touch it.
			i = lower( { id, INT_MAX, INT_MAX, UINT_MAX } );
		}
	}
	settled::Mixture grains( const Site& s, Climate climate = {} ) const {
		if ( !valid( s ) || !climate.valid() )
			return {};
		const auto k = key( s );
		const auto* record = find( k, lower( k ) );
		if ( !record || record->base != finish( s.material ) )
			return {};
		auto value = record->state.grains;
		value.cool( climate );
		return value;
	}
	template <class Conditions = Climate, class Visible = std::nullptr_t>
	void visit( uint64_t receiver, const rigid::Frame& frame, auto accept, Conditions conditions = {},
				const Visible& visible = {} ) const {
		for ( auto i = lower( { receiver, INT_MIN, INT_MIN, 0 } ); i.page < pages.size(); advance( i ) ) {
			const auto& record = at( i );
			const auto& p = record.state;
			const auto s = p.site();
			if ( s.receiver != receiver )
				break;
			if ( p.anchor.kind == Anchor::Kind::Hidden )
				continue;
			const bool shell = p.anchor.kind == Anchor::Kind::Shell;
			const auto point = shell ? p.anchor.pointRadiusCm.xyz : s.pointCm;
			const auto n = shell ? p.anchor.normal() : s.normal;
			const float radius = shell ? p.anchor.pointRadiusCm.w : s.radiusCm;
			const float thickness = shell ? std::min( s.toleranceCm, .4f * radius ) : s.toleranceCm;
			const float depthCm = ( p.wear + p.compression ) * record.base->data.skinUm * 1.e-4f;
			const V3 centre = frame.centre + simd_mul( frame.axes, point );
			const auto normal = simd_mul( frame.axes, n );
			if constexpr ( !std::is_same_v<Visible, std::nullptr_t> )
				if ( !visible( centre, radius, normal, thickness ) )
					continue;
			// The paired visitor uses one query at the physical site for
			// both pigment and optical priority. Stamp-only visitors retain
			// the original climate or caller-coordinate sampler contract.
			constexpr bool paired = !std::is_invocable_v<decltype( accept ), SurfaceStamp> &&
									std::is_invocable_v<decltype( accept ), SurfaceStamp, Climate>;
			const bool powder = p.grains.kg() > 0.;
			Climate climate{};
			if constexpr ( paired )
				climate = conditions( s );
			else if ( powder ) {
				if constexpr ( std::is_invocable_v<Conditions, V3> )
					climate = conditions( shell ? frame.centre + simd_mul( frame.axes, s.pointCm ) : centre );
				else
					climate = conditions;
			}
			settled::Appearance film{};
			if ( powder ) {
				const auto area = s.areaM2();
				film = settled::appearance( p.grains, area, area * record.base->data.dustLimitKgM2, climate );
			}
			const SurfaceStamp stamp{ simd_make_float4( centre, radius ),
									  simd_make_float4( normal, depthCm ),
									  { p.wear, p.compression, film.opacity, thickness },
									  film.pigment };
			if constexpr ( paired )
				accept( stamp, climate );
			else
				accept( stamp );
		}
	}
};

struct Read {
	const Ledger& before;
	Project project{};
};
struct Layer {
	auto receive( const auto& request, const Change& ) const {
		return fx::defer<Change, Status, Read>(
			[c = request.contact]( const Read& read ) { return read.before.preview( c, read.project ); } );
	}
};
struct Request {
	using Receivers = Components<Layer>;
	using Reply = Change;
	using Error = Status;
	using Services = Read;
	Contact contact;
	Change initial() const { return {}; }
};
template <class Emit>
[[nodiscard]] inline Reply apply( const Registry& registry, Entity e, Ledger& ledger, const Contact& c,
								  Emit&& emit, Project project = nullptr ) {
	const auto result = e.send( Request{ c } ).run( Context<Read>{ registry, { ledger, project } } );
	if ( result )
		return ledger.commit( result.value(), emit );
	const auto& why = result.error();
	const Status status = why.index() == 1								 ? std::get<Status>( why )
						  : std::get<Delivery>( why ) == Delivery::Stale ? Status::Stale
																		 : Status::Unhandled;
	Reply rejected{ status, 0, std::isfinite( c.depositKg ) ? std::max( 0.f, c.depositKg ) : 0.f };
	if ( c.arrival ) {
		rejected.parcel = decline( status, *c.arrival );
		rejected.rejectedKg = rejected.parcel.rejectedKg;
	}
	return rejected;
}
[[nodiscard]] inline Reply apply( const Registry& registry, Entity e, Ledger& ledger, const Contact& c ) {
	return apply( registry, e, ledger, c, []( const Lift& ) { return false; } );
}
[[nodiscard]] inline Receipt settle( const Registry& registry, Entity e, Ledger& ledger, const Site& site,
									 const Parcel& packet, Climate climate = {}, Project project = nullptr ) {
	return apply(
			   registry, e, ledger, Contact{ site, 0, 0, 0, climate, packet },
			   []( const Lift& ) { return false; }, project )
		.parcel;
}
inline float grip( const Ledger& ledger, const rigid::CollisionSite& hit, float wet01, float snow01 ) {
	if ( ( !ledger.size() && wet01 <= 0 && hit.wetA <= 0 && hit.wetB <= 0 ) || snow01 >= 1 )
		return 1.f;
	auto sample = [&]( uint64_t id, Material material, const rigid::Frame& f, V3 n, float wet ) {
		return ledger.sample( site( id, material, f, hit.pointCm, n ), std::max( wet01, wet ), snow01 )
			.gripRatio;
	};
	return std::sqrt( sample( hit.a, hit.materialA, hit.frameA, -hit.normal, hit.wetA ) *
					  sample( hit.b, hit.materialB, hit.frameB, hit.normal, hit.wetB ) );
}

// A bounded visible subset, independent of simulation residency and order.
// Hash collisions only add possible candidates. The shader still checks
// the normal, plane distance and radial footprint of each set bit.
class Writer {
	struct Ranked {
		float distance, priority, wetness;
		Material material;
		uint64_t receiver;
		SurfaceStamp stamp;
		auto rank() const {
			const auto& p = stamp.centreRadiusCm;
			const auto& n = stamp.normalDepthCm;
			return std::tuple{ priority,	 distance,	   receiver,	 float( p.x ), float( p.y ),
							   float( p.z ), float( n.x ), float( n.y ), float( n.z ) };
		}
	};
	static constexpr unsigned limit = std::extent_v<decltype( SurfacePage::rows )>;
	static_assert( limit <= 32 );
	std::array<Ranked, limit> rows{};
	V3 focus;
	static_assert( Ledger::capacity >= chart_grid::capacity );
	const Lens* lens;
	chart_grid::Packing* expanded;
	unsigned count = 0, seen = 0, clipped = 0;
	bool ranked = false;

public:
	explicit Writer( V3 focusCm, const Lens* view = nullptr, chart_grid::Packing* atlas = nullptr )
		: focus( focusCm ), lens( view ), expanded( atlas ) {}
	bool visible( V3 centre, float radius, V3 normal, float thickness ) {
		if ( !lens || lens->visible( centre, radius, normal, thickness ) )
			return true;
		++clipped;
		return false;
	}
	void add( uint64_t receiver, const SurfaceStamp& s, Material material = Material::None,
			  float wetness = 0 ) {
		if ( visible( s.centreRadiusCm.xyz, s.centreRadiusCm.w, s.normalDepthCm.xyz, s.response.w ) )
			addVisible( receiver, s, material, wetness );
	}
	void addVisible( uint64_t receiver, const SurfaceStamp& s, Material material, float wetness ) {
		++seen;
		const auto c = s.centreRadiusCm;
		if ( !receiver || !rigid::bounded( c.xyz, 1.e7f ) ||
			 !( c.w > 0 && c.w <= 2 && s.response.w > 0 && s.response.w <= 2 ) )
			return;
		if ( lens && ( material == Material::None || material >= Material::Count ) )
			throw std::invalid_argument( "Unknown optical surface" );
		// A full submission admits every visible record up to its own
		// capacity. Only a true overflow can change that selection.
		if ( expanded ) {
			const auto evaluate = [&]( const SurfaceStamp& mark, uint8_t type, float wet, unsigned order ) {
				const float cost = lens ? -lens->importance( mark, Material( type ), wet ) : 0.f;
				return chart_grid::Rank{ cost, simd_length_squared( mark.centreRadiusCm.xyz - focus ), order };
			};
			if ( expanded->offer( receiver, s, uint8_t( material ), wetness, evaluate ) !=
				 chart_grid::Append::Accepted )
				throw std::logic_error( "Unordered, oversized or invalid visible chart" );
			if ( count == limit ) {
				--seen;
				return;
			}
		}
		// At or below budget, retain even a foreshortened or optically
		// neutral mark. Compute expensive comparisons only on overflow.
		if ( lens && count == limit && !ranked ) {
			for ( auto& x : rows )
				x.priority = -lens->importance( x.stamp, x.material, x.wetness );
			std::sort( rows.begin(), rows.end(),
					   []( const auto& a, const auto& b ) { return a.rank() < b.rank(); } );
			ranked = true;
		}
		const float priority = ranked ? -lens->importance( s, material, wetness ) : 0.f;
		const Ranked item{ simd_length_squared( c.xyz - focus ), priority, wetness, material, receiver, s };
		if ( count == limit && item.rank() >= rows.back().rank() )
			return;
		unsigned i = std::min( count, limit - 1 );
		while ( i && item.rank() < rows[i - 1].rank() ) {
			rows[i] = rows[i - 1];
			--i;
		}
		rows[i] = item;
		if ( count < limit )
			++count;
	}
	SurfacePage finish( std::array<uint64_t, 32>* owners = nullptr ) const {
		if ( owners )
			owners->fill( 0 );
		SurfacePage page{};
		page.count = count;
		const unsigned excess = expanded ? expanded->seal() : 0;
		page.dropped = seen - count + excess;
		page.spare[1] = clipped;
		for ( unsigned i = 0; i < count; ++i ) {
			const auto& s = excess ? expanded->stamp( i ) : rows[i].stamp;
			const auto receiver = excess ? expanded->owner( i ) : rows[i].receiver;
			page.rows[i] = s;
			// Report IDs in final visible order. Static town geometry may
			// sample only its own category. A moving solid uses its exact ID.
			if ( owners )
				( *owners )[i] = receiver;
			if ( ( receiver >> 60 ) == 1 )
				page.spare[0] |= 1u << i;
			const auto c = s.centreRadiusCm;
			const float reach = c.w + s.response.w + .01f;
			const V3 lo = c.xyz - reach, hi = c.xyz + reach;
			for ( int z = surfaceMetre( lo.z ); z <= surfaceMetre( hi.z ); ++z )
				for ( int y = surfaceMetre( lo.y ); y <= surfaceMetre( hi.y ); ++y )
					for ( int x = surfaceMetre( lo.x ); x <= surfaceMetre( hi.x ); ++x )
						page.cells[surfaceCellKey( x, y, z )] |= 1u << i;
		}
		return page;
	}
};
} // namespace orra::physics::surface
