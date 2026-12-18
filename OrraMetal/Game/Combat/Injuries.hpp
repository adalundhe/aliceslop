#pragma once
#include "Game/Combat/Damage.hpp"
#include "Game/Combat/GuardImpact.hpp"
#include "Game/Combat/GuardBearing.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <iterator>

namespace orra::impact {
// Uncharted loads cannot enter the injury journal. Multiple committed
// loads from the same solve are reduced once and consumed at its owner
// barrier. Serial space remains local to the combat exchange.
struct WorldLoad {
	V3 impulseNs{};
	uint64_t serial = 0, first = 0, provenance = 0;
	uint32_t recipient = 0, count = 0;
	bool active() const { return serial != 0; }
	bool valid() const {
		return active() ? first && first <= serial && recipient && count && count - 1 <= serial - first &&
							  std::isfinite( simd_length_squared( impulseNs ) )
						: !first && !recipient && !count && !provenance && simd_all( impulseNs == V3{} );
	}
	bool include( uint64_t sequence, uint32_t who, V3 value, uint64_t arrival, uint64_t source,
				  uint64_t site ) {
		if ( !who || ( recipient && who != recipient ) || sequence <= serial || !arrival || !source || !site ||
			 !std::isfinite( simd_length_squared( impulseNs + value ) ) || count == UINT32_MAX )
			return false;
		if ( !count )
			first = sequence;
		impulseNs += value;
		serial = sequence;
		recipient = who;
		++count;
		provenance = std::rotl( provenance, 11 ) ^ arrival ^ std::rotl( source, 19 ) ^ std::rotl( site, 43 );
		return true;
	}
	uint64_t digest() const {
		if ( !active() )
			return 0;
		uint64_t h = serial ^ std::rotl( first, 49 ) ^ std::rotl( provenance, 27 ) ^
					 ( uint64_t( recipient ) << 32 ) ^ count;
		for ( float f : { impulseNs.x, impulseNs.y, impulseNs.z } )
			h = ( h ^ std::bit_cast<uint32_t>( f ) ) * 1099511628211ull;
		return h;
	}
};
// Contacts recorded after both bodies move are consumed on the following
// simulation tick. Visibility, render frames and sound cannot create hits.
struct Batch {
	static constexpr size_t capacity = 4;
	std::array<Hit, capacity> records{};
	size_t count = 0;
	Entity addressed{};
	WorldLoad support{};
	bool loaded() const { return count || support.active(); }
	void add( const Hit& h ) {
		if ( count >= capacity )
			throw std::length_error( "Contact batch full" );
		if ( !h.valid() || ( count && records[count - 1].serial >= h.serial ) )
			throw std::invalid_argument( "Unordered impact" );
		records[count++] = h;
	}
	bool valid() const {
		if ( count > capacity || !support.valid() || ( support.active() && support.recipient != nell ) )
			return false;
		for ( size_t i = 0; i < count; ++i )
			if ( !records[i].valid() || ( i && records[i].serial <= records[i - 1].serial ) )
				return false;
		return true;
	}
	// Encounter solvers ask for the connected impact they just committed.
	// A later detached arrival can legitimately occupy the final slot.
	const Hit& lastContact() const {
		for ( size_t i = count; i > 0; --i )
			if ( records[i - 1].shape.delivery == Delivery::Contact )
				return records[i - 1];
		throw std::logic_error( "Missing connected impact" );
	}
	const Hit* begin() const { return records.data(); }
	const Hit* end() const { return begin() + count; }
	uint64_t digest() const {
		uint64_t key = count ^ std::rotl( support.digest(), 9 );
		for ( const auto& h : *this )
			key = std::rotl( key, 11 ) ^ h.digest();
		return key;
	}
};

// Persistent scar on an anatomical site. Contact decorations are limited,
// functional loss is independent of this budget. Sent to the GPU in bind
// coordinates so the mark follows the full skin and garment deformation.
struct Mark {
	Location site{};
	Change change{};
	Medium material{};
	Debris debris{};
	float sizeCm = 0, spanCm = 0, severity = 0, age = 0, roll = 0;
	bool active() const { return severity > 0.f; }
	bool valid() const {
		return severity >= 0.f && severity <= 1.f && change < Change::Flex && material < Medium::Count &&
			   debris < Debris::Count && age >= 0.f && age <= 1800.f && std::abs( roll ) <= 7.f &&
			   sizeCm >= 0.f && sizeCm <= 64.f && spanCm >= 0.f && spanCm <= 64.f &&
			   ( !active() || ( site.valid() && sizeCm > 0.f && spanCm > 0.f ) );
	}
	bool operator==( const Mark& b ) const {
		return site.part == b.site.part && simd_all( site.bindCm == b.site.bindCm ) &&
			   simd_all( site.facing == b.site.facing ) && change == b.change && material == b.material &&
			   debris == b.debris && sizeCm == b.sizeCm && spanCm == b.spanCm && severity == b.severity &&
			   age == b.age && roll == b.roll;
	}
	float priority() const { return severity / ( 1.f + .26f * age ); }
};
struct Record {
	static constexpr size_t marks = 12;
	std::array<Condition, Location::capacity> parts{};
	std::array<Mark, marks> surface{};
	combat::Vitality vitals{};
	uint32_t residual = 0; // Fractions of a local vitality unit at the save boundary.
	bool valid() const {
		if ( !vitals.valid() || residual >= combat::Vitality::subdivisions ||
			 ( residual && !vitals.nextChange() ) )
			return false;
		for ( const auto& q : parts )
			if ( !q.valid() )
				return false;
		for ( const auto& q : surface )
			if ( !q.valid() )
				return false;
		return true;
	}
	bool operator==( const Record& ) const = default;
};
// Constructible only from the confirmed outcome on the other body.
// An empty sample or incidental contact cannot authorize recovery.
class Reply {
public:
	uint64_t serial() const { return sequence; }
	uint32_t stroke() const { return action; }
	// Audio has only four sequence bits. A return must name the actual
	// opponent and carry the full sequence from a resolved contact.
	const combat::GuardImpact& support() const { return impact; }
	bool returnedBy( uint32_t id ) const { return turned && sequence && id && opponent == id; }

private:
	friend struct Event;
	friend class Flights;
	friend class Exchange;
	friend struct Intercept;
	friend class Injuries;
	uint64_t sequence = 0;
	uint32_t action = 0, taken = 0, opponent = 0;
	bool turned = false;
	combat::GuardImpact impact{};
	combat::Effect resonance = combat::Effect::None;
};
// An accepted reply has a serial even when it restored nothing. This
// receipt describes the instant before subsequent incoming contacts.
struct Redemption {
	uint64_t serial = 0;
	uint32_t restored = 0;
	combat::Effect cleansed = combat::Effect::None;
};
// A resource is shared across recipients. Persistent saves contain only
// the mutable record. No pointer or component slot is ever serialized.
using ContactProfile = resources::CombatProfile::Data;
static_assert( [] {
	constexpr auto p = resources::CombatProfile::Standard.data;
	return p.localPoints >= 0 && p.localPoints <= 1.e6f && p.bodyPoints >= 0 && p.bodyPoints <= 1.e6f &&
		   p.strainPoints >= 0 && p.strainPoints <= 1.e6f && p.blockScale >= 0 && p.blockScale <= 1 &&
		   p.resistAt >= 0 && p.resistAt <= 1;
}() );
class Injuries {
	using Vitality = combat::Vitality;
	static float ageAt( const Mark& mark, double elapsed ) {
		return elapsed > 0. && mark.active() ? float( std::min( 1800., double( mark.age ) + elapsed ) )
											 : mark.age;
	}
	// Borrow the unchanged record until its next write. The elapsed sample
	// belongs to each iterator, so a temporary view can disappear immediately.
	struct Marks {
		struct Iterator {
			using value_type = Mark;
			using difference_type = std::ptrdiff_t;
			using iterator_category = std::input_iterator_tag;
			using pointer = void;
			using reference = Mark;
			const Mark* row = nullptr;
			double elapsed = 0;
			Mark operator*() const {
				auto value = *row;
				value.age = ageAt( value, elapsed );
				return value;
			}
			Iterator& operator++() {
				++row;
				return *this;
			}
			Iterator operator++( int ) {
				auto previous = *this;
				++*this;
				return previous;
			}
			bool operator==( const Iterator& other ) const { return row == other.row; }
		};
		const Mark* rows;
		double elapsed;
		size_t size() const { return Record::marks; }
		Iterator begin() const { return { rows, elapsed }; }
		Iterator end() const { return { rows + size(), elapsed }; }
		Mark operator[]( size_t i ) const { return *Iterator{ rows + i, elapsed }; }
		Mark front() const { return ( *this )[0]; }
	};

public:
	Injuries() = default;
	const auto& profile() const { return *episode.base; }
	explicit Injuries( const Record& s ) : episode{ &resources::CombatProfile::Standard, s } {
		if ( !s.valid() )
			throw std::invalid_argument( "Invalid damage record" );
		schedule();
		for ( size_t j = 0; j < s.parts.size(); ++j )
			if ( s.parts[j] != Condition{} ) {
				used |= 1u << j;
				if ( s.parts[j].changing() )
					changing |= 1u << j;
			}
		for ( const auto& q : s.surface )
			aging |= q.active() && ( q.age < 1800.f || !( used & ( 1u << q.site.part ) ) );
	}
	// A read projects the current time without changing a deadline or
	// allocating. Pose and material readers borrow the physical rows only.
	Record snapshot() const {
		auto result = episode.state;
		result.vitals = vitals();
		if ( const auto elapsed = markTime.elapsed(); elapsed > 0. )
			for ( auto& mark : result.surface )
				mark.age = ageAt( mark, elapsed );
		return result;
	}
	const auto& parts() const { return episode.state.parts; }
	auto marks() const { return Marks{ episode.state.surface.data(), markTime.elapsed() }; }
	bool physical() const { return used != 0; }
	bool depleted() const { return episode.state.vitals.depleted(); }
	Vitality vitals() const {
		auto current = episode.state.vitals;
		current.advance( pending, resting );
		return current;
	}
	double nextVitalChange() const {
		if ( !deadline )
			return std::numeric_limits<double>::infinity();
		return ( double( deadline - pending ) -
				 ( double( episode.state.residual ) + remainder ) / Vitality::subdivisions ) /
			   Vitality::rate;
	}
	const Condition& part( unsigned slot ) const { return episode.state.parts.at( slot ); }
	bool active() const { return physical() || deadline || episode.state.vitals.life < Vitality::full; }
	bool awake() const {
		return changing || deadline ||
			   ( aging && !markTime.owner && ( markTime.offset == 0. || remainingAge() > 0. ) );
	}
	bool needsRecovery() const { return deadline || episode.state.vitals.life < Vitality::full; }
	bool reacting() const {
		// A settling mark or permanent loss alone is not a motion.
		for ( uint32_t bits = changing; bits; bits &= bits - 1 ) {
			const auto& q = episode.state.parts[std::countr_zero( bits )];
			if ( q.shock > 0.f || ( q.detached && q.separation < 1.f ) )
				return true;
		}
		return false;
	}
	bool atRest() const { return resting; }
	void setResting( bool value ) {
		if ( resting == value )
			return;
		resumeMarks();
		settleTime();
		resting = value;
		schedule();
	}
	// One reply per confirmed stroke or deflection, even when several
	// targets participate. Serial numbers belong to the current exchange.
	bool fresh( uint64_t serial ) const { return serial > last; }
	// Body loads share the publication order but can straddle other
	// events in the same interval. Remember the whole admitted range.
	bool admitSupport( const WorldLoad& load, uint32_t target ) {
		if ( !target || load.recipient != target || !load.active() || !load.valid() ||
			 load.first <= lastSupport || !fresh( load.first ) )
			return false;
		lastSupport = load.serial;
		return true;
	}
	// A single owner consumes support, credit and ordered material hits
	// together. Earlier hits in this packet remain eligible until then.
	// A later packet may never reopen a gap below any accepted serial.
	void sealDeliveries() { last = std::max( last, std::max( lastAnswer, lastSupport ) ); }
	bool accepts( const Reply& reply ) const {
		if ( reply.sequence <= std::max( last, lastAnswer ) )
			return false;
		// The monotonically increasing action counter skips zero on wrap.
		const uint32_t delta = reply.action - lastStroke;
		return !reply.action || !lastStroke || ( delta && delta < 0x80000000u );
	}
	bool confirmedStroke( const Reply& reply ) const {
		return reply.action && reply.sequence && reply.sequence == lastAnswer && reply.action == lastStroke;
	}
	bool confirm( const Reply& reply ) { return redeem( reply ).serial != 0; }
	uint32_t disabled() const { return mask( false ); }
	uint32_t detached() const { return mask( true ); }
	Response receive( const Hit& hit, const Part& tissue ) {
		if ( hit.serial && hit.serial <= last )
			return {};
		return commit( hit, tissue, evaluate( hit, tissue ) );
	}

private:
	friend class Events;
	void wearLoad( const combat::GuardDrive& d, V3 impulseNs ) {
		const auto load = combat::bearing( d, impulseNs );
		if ( !load.effective() )
			return;
		const unsigned k = anatomy::bone( d.site.part );
		auto& joint = episode.state.parts[k];
		if ( joint.detached )
			return;
		joint.load( load, false );
		used |= 1u << k;
		changing |= 1u << k;
	}
	Redemption redeem( const Reply& reply ) {
		if ( !accepts( reply ) )
			return {};
		resumeMarks();
		lastAnswer = reply.sequence;
		if ( reply.action )
			lastStroke = reply.action;
		settleTime();
		const auto gain = episode.state.vitals.redeem( reply.taken, reply.turned, reply.resonance );
		const auto& support = reply.impact;
		if ( reply.returnedBy( support.drive.source ) && support.serial == reply.sequence &&
			 support.site == support.drive.site.part )
			wearLoad( support.drive, support.impulseNs );
		schedule();
		return { reply.sequence, gain.restored, gain.cleansed };
	}
	Response commit( const Hit& hit, const Part& tissue, Response r ) {
		if ( !fresh( hit.serial ) )
			return {};
		if ( !r.effective() )
			return r;
		const auto k = hit.site.part;
		auto& organ = episode.state.parts[k];
		if ( organ.detached )
			return {};
		resumeMarks();
		last = hit.serial;
		settleTime();
		if ( hit.shape.delivery == Delivery::Hex ) {
			episode.state.vitals.lose( 0, r.outcome.applied, false );
			schedule();
			return r;
		}
		used |= 1u << k;
		organ.load( r, tissue.detachable );
		if ( hit.recipient == nell && hit.guarded && anatomy::carried( k ) && r.transfer.moving() ) {
			const auto& t = r.transfer;
			wearLoad( combat::GuardDrive::from( hit, { t.normalNs, t.slideNs, t.energyJ, t.areaCm2 } ),
					  t.impulseNs );
		}
		changing |= 1u << k;
		r.outcome = settle( episode.state.vitals, hit, tissue, organ, r, profile().data );
		schedule();
		if ( r.change != Change::Flex ) {
			writeMark( hit, r, tissue.surface );
			aging = true;
		}
		return r;
	}

public:
	void advance( float dt ) {
		if ( !( dt >= 0.f && std::isfinite( dt ) ) )
			throw std::invalid_argument( "Invalid damage interval" );
		if ( dt == 0 )
			return;
		resumeMarks();
		if ( !awake() )
			return;
		if ( deadline ) {
			// 120 seconds exceeds the longest possible unrefreshed
			// episode. No iteration per expired quantum or effect callback.
			const double scaled = localTime( dt ) * Vitality::subdivisions + remainder;
			const auto rounded = uint32_t( scaled + .5 );
			remainder = scaled - double( rounded );
			const uint32_t units = rounded + episode.state.residual;
			episode.state.residual = units % Vitality::subdivisions;
			pending += units / Vitality::subdivisions;
			if ( pending >= deadline ) {
				settleTime();
				schedule( true );
			}
		}
		const uint32_t prior = used;
		for ( uint32_t bits = changing; bits; bits &= bits - 1 ) {
			const auto k = std::countr_zero( bits );
			auto& q = episode.state.parts[k];
			q.advance( dt );
			if ( !q.changing() ) {
				changing &= ~( 1u << k );
				if ( q == Condition{} )
					used &= ~( 1u << k );
			}
		}
		if ( !aging && used == prior )
			return;
		aging = false;
		for ( auto& q : episode.state.surface )
			if ( q.active() ) {
				q.age = std::min( 1800.f, q.age + dt );
				if ( ( used & ( 1u << q.site.part ) ) == 0u )
					q = {};
				else
					aging |= q.age < 1800.f;
			}
	}
	uint64_t digest() const { return digestAt( markTime.elapsed() ); }

private:
	friend class Cases;
	// Only Cases lends a stable, monotone clock at its owner barrier.
	// Offset is the exact start epoch while linked. Copies freeze elapsed
	// seconds instead, keeping neither a borrowed pointer nor rounded ages.
	struct MarkTime {
		const double* owner = nullptr;
		double offset = 0;
		double elapsed() const noexcept { return owner ? std::max( 0., *owner - offset ) : offset; }
		MarkTime() = default;
		MarkTime( const MarkTime& src ) noexcept : offset( src.elapsed() ) {}
		MarkTime& operator=( const MarkTime& src ) noexcept {
			if ( this != &src ) {
				offset = src.elapsed();
				owner = nullptr;
			}
			return *this;
		}
	} markTime;
	bool onlyMarks() const {
		if ( !aging || changing || deadline )
			return false;
		// A restored orphan must be cleared on the first positive step.
		for ( const auto& mark : episode.state.surface )
			if ( mark.active() && !( used & ( 1u << mark.site.part ) ) )
				return false;
		return true;
	}
	double remainingAge() const {
		double left = 0;
		for ( const auto& mark : episode.state.surface )
			if ( mark.active() )
				left = std::max( left, 1800. - double( mark.age ) );
		return std::max( 0., left - markTime.elapsed() );
	}
	double markOffset() const { return markTime.owner ? markTime.offset : 0.; }
	void suspendMarks( const double& ownerClock ) {
		if ( !markTime.owner ) {
			markTime.offset = ownerClock - markTime.offset;
			markTime.owner = &ownerClock;
		}
	}
	void rebindMarks( const double& ownerClock, const Injuries& from ) {
		if ( from.markTime.owner ) {
			markTime.offset = from.markTime.offset;
			markTime.owner = &ownerClock;
		}
	}
	void resumeMarks() {
		if ( !markTime.owner && markTime.offset == 0. )
			return;
		const double elapsed = markTime.elapsed();
		markTime.owner = nullptr;
		markTime.offset = 0.;
		if ( elapsed == 0. )
			return;
		aging = false;
		for ( auto& mark : episode.state.surface )
			if ( mark.active() ) {
				mark.age = ageAt( mark, elapsed );
				aging |= mark.age < 1800.f;
			}
	}
	uint64_t digestAt( double elapsed ) const {
		uint64_t key = last ^ uint64_t( used ) ^ std::rotl( lastSupport, 17 );
		auto mix = [&]( uint32_t v ) { key = ( key ^ v ) * 1099511628211ull; };
		if ( deadline || episode.state.vitals.life < Vitality::full )
			vitals().visit( mix );
		if ( !resting && active() )
			mix( 1u );
		if ( remainder != 0 ) {
			const auto bits = std::bit_cast<uint64_t>( remainder );
			mix( uint32_t( bits ) );
			mix( uint32_t( bits >> 32 ) );
		}
		if ( lastAnswer || episode.state.residual ) {
			mix( uint32_t( lastAnswer ) );
			mix( uint32_t( lastAnswer >> 32 ) );
			mix( lastStroke );
			mix( episode.state.residual );
			mix( 0 );
		}
		auto scalar = [&]( float v ) { mix( std::bit_cast<uint32_t>( v ) ); };
		for ( uint32_t bits = used; bits; bits &= bits - 1 ) {
			const auto& q = episode.state.parts[std::countr_zero( bits )];
			for ( auto x :
				  { q.stain, q.opening, q.strain, q.integrityLoss, q.shock, q.inhibition, q.separation } )
				scalar( x );
			mix( q.disabled + 2 * q.detached );
		}
		for ( const auto& q : episode.state.surface )
			if ( q.active() ) {
				mix( q.site.part | ( uint32_t( q.change ) << 8 ) | ( uint32_t( q.material ) << 16 ) |
					 ( uint32_t( q.debris ) << 24 ) );
				for ( auto v : { q.site.facing, q.site.bindCm } )
					for ( float f : { v.x, v.y, v.z } )
						scalar( f );
				for ( auto f : { q.sizeCm, q.spanCm, q.severity, ageAt( q, elapsed ), q.roll } )
					scalar( f );
			}
		return key;
	}

	Instance<ContactProfile, Record> episode{ &resources::CombatProfile::Standard, {} };
	uint64_t last = 0, lastAnswer = 0, lastSupport = 0;
	uint32_t lastStroke = 0;
	// Seconds are accepted at the boundary. Carry the error of rounding
	// a subdivision across intervals, including fractional owner rates.
	// Preserve exact integer quanta and unambiguous binary32 reciprocals.
	static double localTime( float seconds ) {
		constexpr double rate = Vitality::rate;
		if ( seconds == float( 1. / rate ) )
			return 1.;
		if ( seconds >= 120.f )
			return rate * 120.;
		const auto elapsed = double( seconds ) * rate;
		const auto whole = std::floor( elapsed + .5 );
		if ( float( whole / rate ) == seconds )
			return whole;
		const auto hz = std::floor( 1. / double( seconds ) + .5 );
		if ( hz >= 1. && hz <= 1.e6 && float( 1. / hz ) == seconds )
			return rate / hz;
		return elapsed;
	}
	double remainder = 0;
	bool resting = true, aging = false;
	uint32_t pending = 0, deadline = 0, changing = 0;
	void settleTime() {
		episode.state.vitals.advance( pending, resting );
		pending = 0;
	}
	void schedule( bool reachedDeadline = false ) {
		deadline = episode.state.vitals.nextChange( resting );
		// An explicit pause keeps progress already earned. A final timed
		// expiry ends on a whole unit. Its trailing idle time earns nothing.
		if ( !deadline && ( reachedDeadline || episode.state.vitals.life == Vitality::full ) ) {
			episode.state.residual = 0;
			remainder = 0;
		}
	}
	uint32_t used = 0;
	uint32_t mask( bool separation ) const {
		uint32_t result = 0;
		for ( uint32_t bits = used; bits; bits &= bits - 1 ) {
			const auto k = std::countr_zero( bits );
			const auto& q = episode.state.parts[k];
			if ( separation ? q.detached : q.disabled )
				result |= 1u << k;
		}
		return result;
	}
	void writeMark( const Hit& hit, const Response& r, Medium medium ) {
		Mark* keep = &episode.state.surface.front();
		for ( auto& q : episode.state.surface ) {
			if ( q.active() && q.site.part == hit.site.part && q.change == r.change &&
				 simd_distance( q.site.bindCm, hit.site.bindCm ) < .62f * q.sizeCm &&
				 simd_dot( q.site.facing, hit.site.facing ) > .65f ) {
				q.age = 0.f;
				q.severity = unionOf( q.severity, r.local );
				q.sizeCm = std::max( q.sizeCm, r.sizeCm );
				q.spanCm = std::max( q.spanCm, r.spanCm );
				return;
			}
			if ( q.priority() < keep->priority() )
				keep = &q;
		}
		if ( keep->priority() > r.local )
			return;
		float angle = .0000958738f * float( ( hit.serial * 0x9e3779b9u ) >> 16 & 65535u );
		if ( simd_length_squared( hit.slideInBind ) > .0225f ) {
			const auto n = hit.site.facing;
			const V3 up = fabsf( n.z ) < .9f ? V3{ 0, 0, 1 } : V3{ 0, 1, 0 };
			const V3 side = simd_normalize( simd_cross( up, n ) ), along = simd_cross( n, side );
			angle = atan2f( simd_dot( hit.slideInBind, along ), simd_dot( hit.slideInBind, side ) );
		}
		*keep = { hit.site, r.change, medium, r.debris, r.sizeCm, r.spanCm, r.local, 0, angle };
	}
};
} // namespace orra::impact
