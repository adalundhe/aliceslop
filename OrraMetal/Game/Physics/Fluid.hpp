#pragma once
#include "Game/Physics/FluidWind.hpp"
#include "Game/Physics/Shelter.hpp"
#include "Game/Physics/WetBoundary.hpp"
#include "Game/Physics/HydraulicPage.hpp"
#include "Game/Physics/TidalGate.hpp"
#include "Game/Physics/WaterStock.hpp"
#include "Game/Physics/Bays.hpp"
#include "Game/Physics/Throughflow.hpp"
#include <exception>
#include <utility>
#include "Game/Physics/FluidGravity.hpp"
#include "Game/Physics/FluidIncident.hpp"
#include "Game/Physics/FluidContact.hpp"
#include "Game/Physics/WallImpact.hpp"
#include "Game/Physics/FlightThermal.hpp"
#include "Game/Physics/LiquidBinding.hpp"
#include "Game/Physics/LiquidSurface.hpp"
#include "Game/Physics/WaterStress.hpp"
#include "Game/Physics/FluidMobility.hpp"
#include "Game/Physics/FluidRain.hpp"
#include <type_traits>
#include <random>
#include <limits>

namespace orra::physics {
namespace water {
// A positive liquid receipt can rewet an empty bed. A contact
// alone cannot create a free surface or a pressure packet.
enum class Arrival : uint8_t { Contact, Supply };
} // namespace water
namespace water {
// Integral of |grad h|² over an unobstructed packet, averaged over
// phase. The ideal radial signal before pixel filtering is
// h = A (1-u²)² cos(kr-φ), u = e k (r-R), |u| < 1.
// It drives slope detail only. No liquid mass or work is booked here.
inline constexpr float radialWidth = .09f;
inline float packetSlopeAreaCm2( float kPerCm, float radiusCm, float amplitudeCm ) {
	constexpr double e = radialWidth, a = 16 * e * e - 4, b = 6 - 32 * e * e;
	// g(u)=(1-u²)^4+16 e² u²(1-u²)^2. Antiderivatives
	// of g and u g on [0,1]. The inner radius cannot be negative.
	const auto even = []( double x ) {
		const double t = x * x;
		return x * ( 1 + t * ( a / 3 + t * ( b / 5 + t * ( a / 7 + t / 9 ) ) ) );
	};
	const auto odd = []( double x ) {
		const double t = x * x;
		return t * ( .5 + t * ( a / 4 + t * ( b / 6 + t * ( a / 8 + t / 10 ) ) ) );
	};
	const double q = e * kPerCm * radiusCm, v = std::min( q, 1. );
	const double area = q * ( even( 1 ) + even( v ) ) + odd( 1 ) - odd( v );
	return float( ( std::numbers::pi / ( e * e ) ) * amplitudeCm * amplitudeCm * area );
}
} // namespace water

// Sealed rectangles with communicating, equal-width channel mouths.
// cell.rise is the anomaly in liquid depth. solid is displaced volume
// divided by footprint area. Only rise is transported between cells.
class FluidWorld {
public:
	static constexpr int maxBoxes = 64, maxDrivers = 32;

private:
	static constexpr int small = 384, large = 1536, largeCount = 9;
	static constexpr int capacity = maxBoxes * small + largeCount * large;
	static constexpr int maxPackets = 6;
	static constexpr int maxNodes = 2 * ( capacity + maxBoxes + largeCount );
	struct Packet {
		V2 centreCm{};
		float radiusCm{}, amplitudeCm{}, kPerCm{}, phase{};
		float speedCmS{}, limitCm{}; // signed initial velocity and uncommitted amplitude cap
		V2 launchCm{};
		// A nontravelling residue has a decaying velocity and a separate
		// height cap. Radius always measures transport relative to the water.
		float relaxCmS{}, capCm{};
	};
	// Intensive state of the last accepted local thermal solve. The
	// mass and energy ledger stays in Constituents. A zero density
	// indicates no local material update since the original placement.
	struct LocalLiquid {
		double rho{}, kelvin{};
		float viscosity{}, tension{}, salinity{}, bulk{};
		bool operator==( const LocalLiquid& ) const = default;
		liquids::State apply( const liquids::State& source ) const {
			if ( !rho )
				return source;
			auto result = source;
			auto& law = result.surface;
			law.densityKgM3 = rho;
			law.kelvin = kelvin;
			law.bulkPa = bulk;
			law.viscosityPaS = result.response.viscosityPaS = viscosity;
			law.tensionNm = result.response.tensionNm = tension;
			return result;
		}
	};
	struct Cell {
		LocalLiquid local{};
		double exchange{}, delta{}; // external sources and paired transport, metres
		float rise{}, solid{}, target{}, vx{}, vy{}, kickX{}, kickY{}, foam{};
		float wakeHead{};
		float followingM{}; // supply carrying local velocity in this step
		float open = 1.f;
		float supplyM{}, removedM{}; // external depths since last advance

		bool fast{}, hadLiquid = true;
		uint16_t sky{ water::clearSky };
		water::ViscousColumn crossX{}, crossY{};
		float head() const { return rise + solid; }
	};
	struct Grid {
		FluidBox box{};
		liquids::State liquidState{};
		std::shared_ptr<const water::WetBoundary> bank{};
		std::shared_ptr<const water::HydraulicPage> aperture{};
		double exposedM2{}, replacedM3{}, uniformSupplyM{};
		double phaseM3{}, phaseError{};
		water::Pool pool{};
		water::Bays bays{};
		double culvertM3{}, outfallSentM3{}, outfallReceivedM3{}, benchM3{};
		int wetSites{};
		int currentBase = -1;
		std::array<double, 2> offeredNs{}, deliveredNs{}, wallNs{};

		bool hasLiquid = true, depressed{};
		bool gridVisible() const {
			return active || depressed || ( bank && ( peakCm > 0.f || uniformM != 0 ) );
		}
		int first{}, nx{}, ny{}, left = -1, right = -1, bottom = -1, top = -1;
		float dx{}, dy{}, depth{}, peakCm{};
		std::array<Packet, maxPackets> packets{};
		water::Wind wind{};
		water::Incident incident{};
		water::Gravity gravity{};
		water::GravityExtent gravityExtent{};
		uint64_t gravityDigest{};
		water::Rain rain{};
		unsigned openSamples{};
		uint64_t skyDigest{}, openingUntil{};
		bool partial( uint64_t now ) const { return openSamples != 16u * count() || openingUntil > now; }
		double incidentM3{}, uniformM{};
		float wakeOffset{};
		uint64_t connected{};
		float boundCm() const { return peakCm + float( 100. * uniformM ); }
		uint64_t windDigest{}, members{};
		int nodeFirst() const {
			const int slot =
				first < maxBoxes * small ? first / small : maxBoxes + ( first - maxBoxes * small ) / large;
			return 2 * ( first + slot );
		}
		int nodes() const { return ( nx + 1 ) * ( ny + 1 ); }
		int node( int x, int y ) const { return nodeFirst() + y * ( nx + 1 ) + x; }
		bool active{}, dynamic{}, detail{};
		uint64_t neighbours{}, inlets{};
		uint64_t idleDigest{};
		double rainM3{}, runoffM3{}, exchangeM3{};
		int count() const { return nx * ny; }
		double area() const { return double( dx ) * dy; }
		float x( float p ) const { return ( p - box.lowCm.x ) * ( .01f / dx ) - .5f; }
		float y( float p ) const { return ( p - box.lowCm.y ) * ( .01f / dy ) - .5f; }
	};
	struct Touch {
		uint64_t id{};
		V3 p{};
	};
	struct AtRest {
		uint64_t id{};
		V3 p{};
		float radius{}, volume{};
		int reach{};
		bool deferred{};
	};
	struct Changed {
		uint64_t id{};
		rigid::Bounds area{};
		bool phaseEdge{};
	};
	std::array<AtRest, maxBodies> rests_{};
	std::array<uint64_t, maxBodies> applied_{};
	std::array<Changed, 2 * maxBoxes> changes_{};
	int restCount_{}, appliedCount_{}, changeCount_{};
	uint64_t active_{}, detail_{}, revision_{};
	size_t bankWords_{};
	uint64_t depressed_{};
	// A still neighbour contributes a real half-cell at an open
	// mouth. Publish one ring around static losses without clocking it.
	bool drawGrid( const Grid& g ) const {
		return g.gridVisible() || ( g.neighbours & depressed_ & ~active_ ) != 0;
	}
	V3 gravity_ = earth;
	water::Current tide_;
	water::IncidentFetch incidentFetch_{};
	water::WindBasis basis_{};
	V2 air_{};
	float airKgM3_{};
	uint64_t traction_{};
	// Project the prescribed wind through the *receiving* area of each
	// column. Closed faces have no exchange. The seam uses both half
	// cells, including their different widths. No extra rain or foam.
	V2 shearPerDensity( const Grid& g ) const {
		if ( airKgM3_ <= 0.f || !g.openSamples )
			return {};
		return water::shearM2s2( air_ - g.box.currentMps.xy, response( g ).frictionVelocityRatio, airKgM3_,
								 g.box.densityKgM3 );
	}
	void setTraction( const Grid& g ) {
		if ( airKgM3_ > 0.f && g.hasLiquid && g.openSamples && simd_any( air_ != g.box.currentMps.xy ) &&
			 ( g.nx > 1 || g.ny > 1 || g.neighbours ) )
			traction_ |= bit( g );
	}
	void prepareTraction() {
		traction_ = 0;
		if ( airKgM3_ > 0.f )
			for ( int i = 0; i < size_; ++i )
				setTraction( grid_[i] );
	}
	static float loadAtFace( const Cell& a, const Cell& b, float left, float right, float dx, float dy ) {
		if ( left == 0.f && right == 0.f )
			return 0.f;
		const float A = left * float( std::popcount( a.sky ) );
		const float B = right * float( std::popcount( b.sky ) );
		return dx == dy ? ( A + B ) * ( 1.f / 32.f ) : ( dx * A + dy * B ) / ( 16.f * ( dx + dy ) );
	}

	double originXcm_{}, originYcm_{};
	uint64_t exposed_{}, owners_{}, forcing_{}, swell_{};
	// Only an advancing first pressure impulse can release liquid. Particle
	// receipts live separately from the ordered, ephemeral pressure inputs.
	struct Strike {
		uint64_t id{}, reach{}, owner{};
		V3 surfaceCm{}, centreCm{}, flowMps{}, slipMps{}, reactionNs{};
		float radiusCm{}, rimCm{}, start{}, entryNs{}, workJ{}, entrainedKg{};
	};
	// An evaporating parcel is well mixed. The intensive epoch
	// and original-water fraction stay with its existing ticket.
	// Scale each by actual transferred kg only at the two exits.
	struct Lineage {
		double birthS = -1., original{};
	};
	struct Ticket {
		water::Cargo cargo{};
		float radiusCm{};
		water::Parcel parcel{};
		unsigned held{};
		water::Condensed condensed{};
		Lineage history{};
	};
	// Accounts store actual debited cubic metres across liquid density changes.
	struct Account {
		uint64_t reach{};
		double m3{}, correction{};
	};
	struct Transfer {
		static constexpr unsigned slots = water::maxFlights, accounts = 4096,
								  maxStrikes = maxDrivers + maxBodies;
		static constexpr unsigned offersPerInterval = water::AdmissionBudget::maxOffers,
								  trialsPerInterval = water::AdmissionBudget::maxTrials;
		std::vector<Ticket> flights = std::vector<Ticket>( slots );
		std::vector<Account> ledgers = std::vector<Account>( accounts );
		std::vector<Strike> pending = std::vector<Strike>( maxStrikes );
		std::array<uint64_t, slots / 64> used{};
		unsigned inFlight{}, count{}, strikes{};
		water::wall::Queue walls;
		uint64_t sequence{}, accountDigest{};
		double airborneKg{}, exportedKg{}, workJ{};
		unsigned index( uint64_t reach ) const {
			const auto first = ledgers.begin();
			return unsigned( std::lower_bound( first, first + count, reach,
											   []( const Account& a, uint64_t id ) { return a.reach < id; } ) -
							 first );
		}
		double removedM3( uint64_t reach ) const {
			const unsigned i = index( reach );
			return i < count && ledgers[i].reach == reach ? ledgers[i].m3 + ledgers[i].correction : 0;
		}
		static uint64_t accountHash( const Account& a ) {
			// Update just the changed account in a replay stamp.
			uint64_t h = a.reach * 0x9e3779b97f4a7c15ULL;
			h = ( h ^ std::bit_cast<uint64_t>( a.m3 ) ) * 1099511628211ULL;
			return ( h ^ ( h >> 31 ) ^ std::rotl( std::bit_cast<uint64_t>( a.correction ), 17 ) ) *
				   0x9e3779b97f4a7c15ULL;
		}
		void update( uint64_t reach, double debitM3 ) {
			const unsigned i = index( reach );
			if ( i == count || ledgers[i].reach != reach ) {
				if ( count == accounts )
					throw std::logic_error( "No reserved liquid receipt" );
				std::move_backward( ledgers.begin() + i, ledgers.begin() + count, ledgers.begin() + count + 1 );
				ledgers[i] = { reach, debitM3 };
				++count;
			} else {
				Account& a = ledgers[i];
				accountDigest ^= accountHash( a );
				// Compensate unlike magnitudes so an out-of-order return
				// does not keep a spurious open account across eviction.
				const double next = a.m3 + debitM3;
				a.correction += std::abs( a.m3 ) >= std::abs( debitM3 ) ? ( a.m3 - next ) + debitM3
																		: ( debitM3 - next ) + a.m3;
				a.m3 = next;
				if ( a.m3 + a.correction == 0 ) {
					std::move( ledgers.begin() + i + 1, ledgers.begin() + count, ledgers.begin() + i );
					--count;
					return;
				}
			}
			accountDigest ^= accountHash( ledgers[i] );
		}
		// Always reserve one account for each still-unknown destination.
		// Issuing a ticket on a new source may take a second account.
		bool space() const { return inFlight < slots && count + inFlight + 2 <= accounts; }
		water::Cargo offer( double kg ) {
			for ( unsigned i = 0; i < used.size(); ++i )
				if ( ~used[i] ) {
					const unsigned slot = i * 64 + std::countr_one( used[i] );
					return { ++sequence * slots + slot, kg };
				}
			throw std::logic_error( "No free spray ticket" );
		}
		void commit( water::Cargo c, float radiusCm, double energyJ, const water::Parcel& source,
					 const water::Condensed& contents, Lineage history ) {
			const unsigned i = c.id % slots;
			flights[i] = { c, radiusCm, source, 0, contents, history };
			used[i / 64] |= uint64_t{ 1 } << ( i % 64 );
			++inFlight;
			airborneKg += c.kg;
			workJ += energyJ;
		}
		// A refused arrival remains material. Use its already-allocated
		// ticket until a real owner accepts it, with no implicit retries.
		std::vector<water::SettlementArrival> held = std::vector<water::SettlementArrival>( slots );
		unsigned heldCount{};
		double heldKg{}, evaporatedKg{}, vaporJ{}, gasHeatJ{};
		void hold( const water::SettlementArrival& a ) {
			auto& f = flights[a.cargo.id % slots];
			held[heldCount++] = a;
			f.held = heldCount;
			heldKg += a.cargo.kg;
			airborneKg -= a.cargo.kg;
			if ( inFlight == heldCount )
				airborneKg = 0.;
		}
		void retire( water::Cargo c, bool escaped ) {
			const unsigned i = c.id % slots;
			const auto index = flights[i].held;
			if ( index ) {
				--heldCount;
				if ( index - 1 < heldCount ) {
					held[index - 1] = held[heldCount];
					flights[held[index - 1].cargo.id % slots].held = index;
				}
				held[heldCount] = {};
				heldKg -= c.kg;
				if ( !heldCount )
					heldKg = 0.;
			} else
				airborneKg -= c.kg;
			used[i / 64] &= ~( uint64_t{ 1 } << ( i % 64 ) );
			flights[i] = {};
			if ( --inFlight == heldCount )
				airborneKg = 0.;
			if ( escaped )
				exportedKg += c.kg;
		}
	};
	// The surface instance owns the cell masses and velocities. A
	// snapshot shares its immutable material and deep-copies the field.
	struct Surface {
		Transfer drops{};
		std::vector<Cell> cells = std::vector<Cell>( capacity );
		float foamRetention{};
		// The low 24 bits of a node are four six-bit directional gains.
		std::vector<uint32_t> exposure = std::vector<uint32_t>( maxNodes );
		std::vector<water::GravityFetch> gravityFetch = std::vector<water::GravityFetch>( maxNodes );
		// Low 16 bits are independent exterior roof rays. The rest hold
		// the local expiry time for a newly uncovered source cell.
		std::vector<uint64_t> cover = std::vector<uint64_t>( capacity, water::clearSky );
	};
	struct Rainfall {
		bool owns{};
		float requested{}, incident{};
		uint64_t open{}, visible{}, clock{}, uniform{};
		std::array<float, water::rainIntervals> recent{};
		uint64_t receiving() const { return incident > 0 ? open : 0; }
		void project( V3 gravity ) {
			const float strength = simd_length( gravity );
			incident = strength > 0 ? requested * ( std::max( 0.f, -gravity.z ) / strength ) : 0.f;
		}
	} rainfall_;
	Instance<water::Response, Surface> field_;
	const water::Response& response() const { return field_.base->data; }
	static const water::Response& response( const Grid& g ) { return g.liquidState.response; }
	const LocalLiquid& localAt( const Grid& g, V3 point ) const {
		static constexpr LocalLiquid untouched{};
		const int j = cellAt( g, point );
		return j >= 0 ? field_.state.cells[g.first + j].local : untouched;
	}
	static double rho( const Grid& g, const Cell& c ) {
		return c.local.rho > 0. ? c.local.rho : g.liquidState.surface.densityKgM3;
	}
	std::array<Grid, maxBoxes> grid_{};
	std::array<Touch, maxDrivers> previous_{}, current_{};
	int size_ = 0, lastCount_ = 0, thisCount_ = 0;

	static constexpr uint64_t bit( int i ) { return i < 0 ? 0 : uint64_t{ 1 } << i; }
	uint64_t bit( const Grid& g ) const { return bit( int( &g - grid_.data() ) ); }
	template <class Fn> void visit( uint64_t bits, Fn fn ) {
		while ( bits ) {
			const int i = std::countr_zero( bits );
			bits &= bits - 1;
			fn( grid_[i] );
		}
	}
	// The caller supplies a joining parallel-for. A worker owns one
	// entire reach. Adjacent reaches never write each other's cells here.
	template <class Batch, class Fn> void batch( uint64_t bits, Batch& run, Fn fn ) {
		if ( std::has_single_bit( bits ) ) {
			fn( grid_[std::countr_zero( bits )] );
			return;
		}
		if ( !bits )
			return;
		Grid* reaches[maxBoxes];
		int count = 0;
		visit( bits, [&]( Grid& g ) { reaches[count++] = &g; } );
		run( count, [&]( int i ) { fn( *reaches[i] ); } );
	}
	static double openAreaM2( const Grid& g, const Cell& c ) { return g.area() * c.open; }
	static double storageM2( const Grid& g ) {
		return ( g.count() - ( g.aperture ? g.aperture->covered : 0. ) ) * g.area();
	}
	// Register **external** signed transfer only. A float remainder in
	// exchange is conserved in double but it has no independent momentum.
	static void registerExchange( Cell& c, double signedM, bool comoving = false ) {
		c.exchange += signedM;
		if ( signedM < 0 )
			c.removedM += float( -signedM );
		else if ( comoving )
			c.followingM += float( signedM );
		else
			c.supplyM += float( signedM );
	}
	static double suppliedM( const Grid& g, const Cell& c ) { return g.uniformSupplyM + c.supplyM; }
	static water::HydraulicPage::Face gateAt( const Grid& g, int local, bool y ) {
		if ( !g.aperture )
			return {};
		const auto& cell = g.aperture->cells[local];
		return y ? cell.north : cell.east;
	}
	static float exposedFraction( const Grid& g, const Cell& c, int local ) {
		if ( !c.sky || c.open <= 0 )
			return 0;
		if ( c.open == 1.f || !g.aperture )
			return float( std::popcount( c.sky ) ) * .0625f;
		return g.aperture->exposed( local, c.sky );
	}
	static bool insideWall( const Grid& g, V3 pCm ) {
		if ( !g.aperture || !g.bank )
			return false;
		const int x = std::clamp( int( g.x( pCm.x ) + .5f ), 0, g.nx - 1 );
		const int y = std::clamp( int( g.y( pCm.y ) + .5f ), 0, g.ny - 1 );
		const auto& q = g.aperture->cells[y * g.nx + x];
		return q.open <= 0 || ( q.edge && g.bank->solid( V2( pCm.xy - g.box.lowCm.xy ) ) );
	}
	static bool supported( const Grid& origin, const Grid& tile, V3 p, int x, int y ) {
		if ( !origin.bank && !tile.bank )
			return true;
		const int index = y * tile.nx + x;
		const auto* site = tile.aperture ? &tile.aperture->cells[index] : nullptr;
		if ( site && site->open <= 0 )
			return false;
		const V2 anchor =
			site ? site->anchorCm : V2{ 100.f * tile.dx * ( x + .5f ), 100.f * tile.dy * ( y + .5f ) };
		if ( tile.bank && tile.bank->blocked( V2( p.xy - tile.box.lowCm.xy ), anchor ) )
			return false;
		if ( &origin == &tile || !origin.bank )
			return true;
		V2 other = anchor + V2( tile.box.lowCm.xy - origin.box.lowCm.xy );
		return !origin.bank->blocked( V2( p.xy - origin.box.lowCm.xy ), other );
	}
	// Immutable static pages are rebuilt on topology changes only. Both
	// halves of a seam contribute to one opening, even if only one parcel
	// owns the obstruction. East and north own all the signed receipts.
	void rebuildApertures() {
		using Page = water::HydraulicPage;
		std::array<std::shared_ptr<Page>, maxBoxes> pages{};
		Page::Scratch scratch;
		uint64_t mapped = 0;
		for ( int i = 0; i < size_; ++i ) {
			const Grid& g = grid_[i];
			if ( !g.bank || g.bank->lines.empty() )
				continue;
			mapped |= bit( i );
			// A neighbouring chart only needs an aperture overlay if a
			// wetted section can touch its shared one-cell reconstruction.
			// Distant hulls remain available to longer collision sweeps
			// through the original immutable bank.
			const auto mark = [&]( int peer, int axis, bool positive ) {
				if ( peer < 0 || ( mapped & bit( peer ) ) )
					return;
				const auto& n = grid_[peer];
				const V2 size = g.box.highCm.xy - g.box.lowCm.xy;
				const float extent = size[axis];
				const float at = positive ? extent : 0.f;
				const float width = 100.f * ( axis ? std::max( g.dy, n.dy ) : std::max( g.dx, n.dx ) );
				for ( const auto& body : g.bank->groups ) {
					if ( body.high[axis] < at - width || body.low[axis] > at + width ||
						 body.high[1 - axis] < 0 || body.low[1 - axis] > size[1 - axis] )
						continue;
					mapped |= bit( peer );
					return;
				}
			};
			mark( g.left, 0, false );
			mark( g.right, 0, true );
			mark( g.bottom, 1, false );
			mark( g.top, 1, true );
		}
		visit( mapped, [&]( Grid& g ) {
			const int i = int( &g - grid_.data() );
			pages[i] = std::make_shared<Page>( g.box, g.bank.get(), g.nx, g.ny, scratch );
		} );
		visit( mapped, [&]( Grid& g ) {
			auto& page = *pages[&g - grid_.data()];
			if ( g.right >= 0 && pages[g.right] ) {
				const auto& n = grid_[g.right];
				auto& adjacent = *pages[g.right];
				for ( int y = 0; y < g.ny; ++y ) {
					auto& face = page.cells[( y + 1 ) * g.nx - 1].east;
					face = Page::gate( page.side( g.bank.get(), g.nx - 1, y, 0, 1 ),
									   adjacent.side( n.bank.get(), 0, y, 0, 0 ), scratch );
					if ( face.open < 1.f )
						page.cuts = adjacent.cuts = true;
				}
			}
			if ( g.top >= 0 && pages[g.top] ) {
				const auto& n = grid_[g.top];
				auto& adjacent = *pages[g.top];
				for ( int x = 0; x < g.nx; ++x ) {
					auto& face = page.cells[( g.ny - 1 ) * g.nx + x].north;
					face = Page::gate( page.side( g.bank.get(), x, g.ny - 1, 1, 1 ),
									   adjacent.side( n.bank.get(), x, 0, 1, 0 ), scratch );
					if ( face.open < 1.f )
						page.cuts = adjacent.cuts = true;
				}
			}
		} );
		for ( int i = 0; i < size_; ++i ) {
			Grid& g = grid_[i];
			auto& next = pages[i];
			if ( !g.aperture && !next )
				continue;
			if ( next ) {
				next->listWalls( g.bank.get(), g.left >= 0, g.right >= 0, g.bottom >= 0, g.top >= 0, scratch );
				next->pools( scratch );
			}
			g.bays.bind( next.get() );
			const bool had = g.hasLiquid;
			bool changed = false;
			bool wet = false;
			g.wetSites = 0;
			water::Stored settled{};
			float low = std::numeric_limits<float>::max(), high = -low;
			for ( int j = 0; j < g.count(); ++j ) {
				Cell& cell = field_.state.cells[g.first + j];
				const auto* site = next ? &next->cells[j] : nullptr;
				const float open = site ? site->open : 1.f;
				if ( cell.open != open ) {
					// A static chart is a boundary condition on the
					// original fill. Record its occupied reference volume
					// and any displaced dynamic part separately. No mass
					// is redistributed through a newly closed obstacle.
					const double old = cell.open;
					g.replacedM3 +=
						( old - open ) * g.area() * ( double( cell.rise ) + cell.exchange + g.uniformM );
					if ( !open || !cell.open ) {
						const uint16_t sky = cell.sky;
						const float rise = cell.rise;
						const double remainder = cell.exchange;
						cell = Cell{};
						cell.sky = sky;
						cell.rise = rise;
						cell.exchange = remainder;
						cell.hadLiquid = open > 0 && double( g.depth ) + rise + remainder + g.uniformM > 0.;
						if ( !cell.hadLiquid )
							cell.local = {};
					}
					cell.open = open;
					changed = true;
				}
				if ( site && site->east.open == 0 ) {
					cell.vx = cell.kickX = 0;
					cell.crossX = {};
				}
				if ( site && site->north.open == 0 ) {
					cell.vy = cell.kickY = 0;
					cell.crossY = {};
				}
				if ( open > 0 ) {
					low = std::min( low, cell.head() );
					high = std::max( high, cell.head() );
				}
				const bool mobile = open > 0 && mobileM( g, cell ) > 0.;
				wet |= mobile;
				if ( open > 0.f )
					settled.measure( mobileM( g, cell ), double( cell.rise ) + cell.exchange + g.uniformM,
									 cell.solid, openAreaM2( g, cell ) );
				if ( open > 0 && g.bays.split() ) {
					auto& bay = g.bays.of( j );
					const double a = openAreaM2( g, cell );
					bay.areaM2 += a;
					bay.held.measure( mobileM( g, cell ), double( cell.rise ) + cell.exchange + g.uniformM,
									  cell.solid, a );
				}
				g.wetSites += mobile;
			}
			g.aperture = std::move( next );
			g.hasLiquid = wet;
			g.pool.held = settled;
			if ( !wet ) {
				g.active = false;
				active_ &= ~bit( i );
			}
			const float tolerance = std::min( 1.e-5f, g.depth * .01f );
			if ( wet && !g.active && gravity_.z < 0 && high - low > tolerance && drivingPool( g, tolerance ) )
				activate( g );
			if ( !g.active )
				g.idleDigest = cellDigest( g );
			if ( changed || had != wet )
				wake( g.box );
		}
		// A newly opened mouth may join two individually still, level
		// charts whose free surfaces differ. Both donors must wake.
		if ( gravity_.z >= 0 )
			return;
		for ( int i = 0; i < size_; ++i ) {
			Grid& g = grid_[i];
			const auto seam = [&]( int link, bool north ) {
				if ( link < 0 )
					return;
				Grid& other = grid_[link];
				if ( g.active && other.active )
					return;
				const float threshold = std::min( 1.e-5f, g.depth * .01f );
				const int length = north ? g.nx : g.ny;
				for ( int j = 0; j < length; ++j ) {
					const int a = north ? g.count() - g.nx + j : ( j + 1 ) * g.nx - 1;
					const int b = north ? j : j * other.nx;
					if ( gateAt( g, a, north ).open <= 0.f )
						continue;
					const auto& c = field_.state.cells[g.first + a];
					const auto& n = field_.state.cells[other.first + b];
					if ( !c.hadLiquid && !n.hadLiquid )
						continue;
					if ( std::abs( ( double( c.head() ) + g.uniformM ) -
								   ( double( n.head() ) + other.uniformM ) ) > threshold ) {
						activate( g );
						activate( other );
						return;
					}
				}
			};
			seam( g.right, false );
			seam( g.top, true );
		}
	}
	bool drivingPool( const Grid& g, float threshold ) const {
		const auto* page = g.aperture.get();
		if ( !page || page->poolFirst.size() <= 1 )
			return true;
		for ( const auto root : page->poolFirst ) {
			float low = std::numeric_limits<float>::max(), high = -low;
			for ( auto j = root; j != water::HydraulicPage::none; j = page->cells[j].next ) {
				const float h = field_.state.cells[g.first + j].head();
				low = std::min( low, h );
				high = std::max( high, h );
				if ( high - low > threshold )
					return true;
			}
		}
		return false;
	}

	// Called at the joined seam barrier. An owned field holds a kick
	// before its face solve and the actual signed swept area afterwards.
	// Multiplication by the common transverse pitch yields the exact m3
	// used for the two updates. Unadvanced fields have no receipt.
public:
	struct Endpoint {
		uint64_t reach;
		int site, index;
		double mobileM3;
	};

	// Stable names are (reach, site). The packed slot is valid only until
	// setWater. Virtual chart entries in padding never take an allocation.
	struct Map {
		uint64_t name;
		int first, nx, ny;
		liquids::Condition condition;
		double lengthM, rainDensityKgM3;
	};
	void inventoryMap( const auto& read ) const {
		for ( int i = 0; i < size_; ++i ) {
			const Grid& g = grid_[i];
			const double L = g.nx * g.dx, W = g.ny * g.dy;
			if ( g.liquidState.profile )
				read( Map{ g.box.id, g.first, g.nx, g.ny, g.box.condition, L * W / ( 2. * ( L + W ) ),
						   g.box.densityKgM3 } );
		}
	}
	Endpoint station( V3 point ) const {
		const int i = within( point, 1.e7f ) ? column( point ) : -1;
		if ( i < 0 )
			return { 0, -1, -1, 0. };
		const Grid& g = grid_[i];
		const int j = cellAt( g, point );
		if ( j < 0 || j >= g.count() )
			return { 0, -1, -1, 0. };
		const auto& c = field_.state.cells[g.first + j];
		return { g.box.id, j, g.first + j, mobileM( g, c ) * openAreaM2( g, c ) };
	}

	struct FaceTransfer {
		Endpoint lower, upper; // positive volume travels lower -> upper
		bool north;
		float aperture, widthM, perturbationMps;
		double signedM3, speedMps; // actual signed transport / donor wet section
	};

private:
	template <class Fn> void visitFlux( uint64_t touched, Fn&& receiver ) const {
		const auto send = [&]( const Grid& a, const Cell& c, const Grid& b, const Cell& d, bool north,
							   double volume ) {
			if constexpr ( std::is_invocable_v<Fn&, const Grid&, const Cell&, const Grid&, const Cell&, bool,
											   double> ) {
				receiver( a, c, b, d, north, volume );
			} else {
				const auto here = [&]( const Grid& g, const Cell& q ) {
					const int absolute = int( &q - field_.state.cells.data() );
					return Endpoint{ g.box.id, absolute - g.first, absolute,
									 mobileM( g, q ) * openAreaM2( g, q ) };
				};
				const auto from = here( a, c ), to = here( b, d );
				const float aperture = gateAt( a, from.site, north ).open;
				const float width = aperture * ( north ? a.dx : a.dy );
				const double h = volume > 0 ? mobileM( a, c ) : mobileM( b, d );
				const double sectionTime = double( width ) * h * SimulationTick;
				const FaceTransfer flux{ from,	 to,
										 north,	 aperture,
										 width,	 north ? c.vy : c.vx,
										 volume, sectionTime > 0. ? volume / sectionTime : 0. };
				receiver( flux );
			}
		};
		for ( auto m = touched; m; m &= m - 1 ) {
			const Grid& g = grid_[std::countr_zero( m )];
			const auto* first = &field_.state.cells[g.first];
			for ( int y = 0; y < g.ny; ++y ) {
				for ( int x = 0; x < g.nx; ++x ) {
					const int j = y * g.nx + x;
					const Cell& c = first[j];
					if ( c.kickX != 0 ) {
						if ( x + 1 < g.nx ) {
							if ( g.active )
								send( g, c, g, first[j + 1], false, double( c.kickX ) * g.dy );
						} else if ( g.right >= 0 ) {
							const Grid& n = grid_[g.right];
							if ( g.active || n.active )
								send( g, c, n, field_.state.cells[n.first + y * n.nx], false,
									  double( c.kickX ) * g.dy );
						}
					}
					if ( c.kickY != 0 ) {
						if ( y + 1 < g.ny ) {
							if ( g.active )
								send( g, c, g, first[j + g.nx], true, double( c.kickY ) * g.dx );
						} else if ( g.top >= 0 ) {
							const Grid& n = grid_[g.top];
							if ( g.active || n.active )
								send( g, c, n, field_.state.cells[n.first + x], true,
									  double( c.kickY ) * g.dx );
						}
					}
				}
			}
		}
	}
	static bool clearPath( const Grid& a, const Grid& b, V3 p, V3 q ) {
		const auto open = [&]( const Grid& tile ) {
			return !tile.bank ||
				   !tile.bank->blocked( V2( p.xy - tile.box.lowCm.xy ), V2( q.xy - tile.box.lowCm.xy ) );
		};
		return open( a ) && ( &a == &b || open( b ) );
	}
	V3 accessibleMps( const Grid& g, int x, int y ) const { return at( g, x, y ).xyz; }

public:
	enum class Supply : uint8_t {
		Precipitation,
		Arrival,
		Pore,
		Spray,
		Phase,
		Culvert,
		Outfall,
		Spill,
		Withdrawal,
		Bench
	};

	enum class Refusal : uint8_t { Capacity, Precision };
	// A rejection is an observation and never authorizes a debit.
	// Site is a supported contributor inside this hydraulic pocket.
	// For a mouth, site and owner identify the actual attempted receipt.
	struct Rejection {
		uint64_t reach;
		int site;
		double offeredM3, acceptedM3, rejectedM3;
		Supply source;
		uint64_t owner;
		Refusal reason;
	};
	struct Exchange {
		uint64_t reach;
		int site;				  // row-major, -1 denotes uniform supply
		double signedM, signedM3; // positive into the receiving reach
		bool comoving;
		Supply source;
		uint64_t owner{};
	};

private:
	struct Subscriber {
		virtual void receive( const Exchange& ) noexcept = 0;
		virtual void rejected( const Rejection& ) noexcept = 0;

	protected:
		~Subscriber() = default;
	};
	// A scoped consumer belongs to this invocation. A replay copy does
	// not retain the original consumer, including a copy from a callback.
	struct Registry {
		Subscriber* sink{};
		Registry() = default;
		Registry( const Registry& ) noexcept {}
		Registry& operator=( const Registry& ) noexcept {
			sink = nullptr;
			return *this;
		}
	} registry_;
	void commitExchange( Grid& g, Cell& c, double m, bool comoving, Supply source ) {
		if ( m == 0 )
			return;
		// A newly paid layer can precede a withdrawal from the
		// other last wet cell. Its mobile occupancy changes now. The
		// rendered and contact wet edge is still published by finish.
		const bool dry = m > 0. && !c.hadLiquid && mobileM( g, c ) == 0.;
		registerExchange( c, m, comoving );
		if ( dry && mobileM( g, c ) > 0. ) {
			++g.wetSites;
			if ( !g.hasLiquid ) {
				g.hasLiquid = true;
				setTraction( g );
			}
		}
		g.pool.held.add( m * openAreaM2( g, c ) );
		if ( g.bays.split() && c.open > 0.f )
			g.bays.add( int( &c - field_.state.cells.data() ) - g.first, m * openAreaM2( g, c ) );
		if ( g.currentBase >= 0 )
			portLimit( g, c, m );
		if ( auto* sink = registry_.sink ) {
			const int j = int( &c - field_.state.cells.data() ) - g.first;
			sink->receive( Exchange{ g.box.id, j, m, m * openAreaM2( g, c ), comoving, source } );
		}
	}

public:
	// Install a typed local recipient for exact source receipts during
	// one owner's work. This scope never holds a frame-to-frame pointer.
	template <class Receive, class Operation>
	std::invoke_result_t<Operation&&> withExchanges( Receive&& consume, Operation&& operation ) {
		if ( registry_.sink )
			throw std::logic_error( "Nested liquid exchange observer" );
		struct Receiver final : Subscriber {
			std::remove_reference_t<Receive>& fn;
			Receiver( std::remove_reference_t<Receive>& callback ) : fn( callback ) {}
			std::exception_ptr failure{};
			void receive( const Exchange& e ) noexcept override {
				// A failed consumer cannot leave a projected footprint
				// half-applied. Complete the physics interval before
				// returning its first subscriber error to the caller.
				if ( failure )
					return;
				try {
					fn( e );
				} catch ( ... ) {
					failure = std::current_exception();
				}
			}
			void rejected( const Rejection& r ) noexcept override {
				if constexpr ( requires { fn.rejected( r ); } ) {
					if ( failure )
						return;
					try {
						fn.rejected( r );
					} catch ( ... ) {
						failure = std::current_exception();
					}
				}
			}
		} receiver{ consume };
		struct Release {
			Registry& registry;
			~Release() { registry.sink = nullptr; }
		} release{ registry_ };
		registry_.sink = &receiver;
		using Result = std::invoke_result_t<Operation&&>;
		if constexpr ( std::is_void_v<Result> ) {
			std::forward<Operation>( operation )();
			if ( receiver.failure )
				std::rethrow_exception( receiver.failure );
		} else {
			Result result = std::forward<Operation>( operation )();
			if ( receiver.failure )
				std::rethrow_exception( receiver.failure );
			return std::forward<Result>( result );
		}
	}

private:
	void activate( Grid& g ) {
		g.active = true;
		active_ |= bit( g );
	}
	void wake( uint64_t id, rigid::Bounds area ) {
		for ( int i = 0; i < changeCount_; ++i )
			if ( changes_[i].id == id && changes_[i].area.meets( area ) ) {
				changes_[i].area.include( area );
				return;
			}
		if ( changeCount_ == int( changes_.size() ) )
			changes_.back().area.include( area );
		else
			changes_[changeCount_++] = { id, area };
	}
	void wake( const FluidBox& b ) { wake( b.id, { b.lowCm - rigid::skinCm, b.highCm + rigid::skinCm } ); }
	int resting( uint64_t id ) const {
		for ( int i = 0; i < restCount_; ++i )
			if ( rests_[i].id == id )
				return i;
		return -1;
	}
	void displaced( const AtRest& r ) {
		Grid& g = grid_[r.reach];
		activate( g );
		visit( g.neighbours, [&]( Grid& n ) {
			const float rx = std::max( { r.radius * 2.f, 110.f * g.dx, 110.f * n.dx } );
			const float ry = std::max( { r.radius * 2.f, 110.f * g.dy, 110.f * n.dy } );
			if ( r.p.x + rx > n.box.lowCm.x && r.p.x - rx < n.box.highCm.x && r.p.y + ry > n.box.lowCm.y &&
				 r.p.y - ry < n.box.highCm.y )
				activate( n );
		} );
	}
	static bool within( V3 v, float limit ) { return simd_length_squared( v ) <= limit * limit; }
	static bool valid( const FluidBox& b ) {
		const V3 extent = b.highCm - b.lowCm;
		return b.id && within( b.lowCm, 1.e7f ) && within( b.highCm, 1.e7f ) && simd_all( extent >= .01f ) &&
			   b.densityKgM3 >= .01f && b.densityKgM3 <= 1.e5f && within( b.currentMps, 100.f );
	}
	static bool reusable( const FluidBox& a, const FluidBox& b ) {
		return a.id == b.id && a.condition == b.condition && within( a.lowCm - b.lowCm, .005f ) &&
			   within( a.highCm - b.highCm, .005f );
	}
	static Grid layout( const FluidBox& box, int first, int budget ) {
		const V3 span = ( box.highCm - box.lowCm ) * .01f;
		// Keep the short side at a fixed resolution through long runs and
		// short junctions. Otherwise long channels lose a row under budget
		// pressure and their neighbours can no longer exchange flux.
		const float scale =
			std::min( span.x, span.y ) <= 2.f ? .30f : std::max( .30f, std::sqrt( span.x * span.y / budget ) );
		Grid g;
		g.box = box;
		g.first = first;
		g.nx = std::clamp( int( span.x / scale + .5f ), 1, budget );
		g.ny = std::clamp( int( span.y / scale + .5f ), 1, budget );
		if ( span.x >= span.y )
			g.nx = std::min( g.nx, budget / g.ny );
		else
			g.ny = std::min( g.ny, budget / g.nx );
		g.dx = span.x / g.nx;
		g.dy = span.y / g.ny;
		g.depth = span.z;
		g.pool.held.liquidM3 = double( g.depth ) * g.count() * g.area();
		g.wetSites = g.count();
		return g;
	}
	// The zero seed gives exactly zero for pristine storage. A sleeping
	// field retains its last subthreshold state and hash. Only active
	// reaches require a cell scan to make a replay stamp.
	uint64_t cellDigest( const Grid& g ) const {
		const auto pair = []( float x, float y ) {
			return uint64_t( std::bit_cast<uint32_t>( x ) ) |
				   ( uint64_t( std::bit_cast<uint32_t>( y ) ) << 32 );
		};
		uint64_t shape = 0, flow = 0;
		for ( int j = g.first; j < g.first + g.count(); ++j ) {
			const Cell& c = field_.state.cells[j];
			if ( c.local.rho > 0. ) {
				const auto& state = c.local;
				shape = ( shape ^ std::bit_cast<uint64_t>( state.rho ) ) * 1099511628211ull;
				shape = ( shape ^ std::bit_cast<uint64_t>( state.kelvin ) ) * 1099511628211ull;
				shape = ( shape ^ pair( state.viscosity, state.tension ) ) * 1099511628211ull;
				shape = ( shape ^ pair( state.salinity, state.bulk ) ) * 1099511628211ull;
			}
			shape ^= pair( c.wakeHead, float( c.fast ) ) ^ std::bit_cast<uint64_t>( c.exchange );
			shape = ( shape ^ pair( c.rise, c.solid ) ) * 1099511628211ull;
			flow = ( flow ^ pair( c.vx, c.vy ) ) * 0x9e3779b97f4a7c15ull;
			shape = ( shape ^ pair( c.target, c.foam ) ^ std::rotl( std::bit_cast<uint64_t>( c.delta ), 17 ) ) *
					1099511628211ull;
			flow = ( flow ^ pair( c.kickX, c.kickY ) ) * 0x9e3779b97f4a7c15ull;
			flow = ( flow ^ pair( c.crossX.fast.x, c.crossX.fast.y ) ) * 0x9e3779b97f4a7c15ull;
			flow = ( flow ^ pair( c.crossY.fast.x, c.crossY.fast.y ) ) * 0x9e3779b97f4a7c15ull;
			shape ^= std::bit_cast<uint32_t>( c.followingM ) ^ ( uint64_t( !c.hadLiquid ) << 42 );
			shape ^= pair( c.supplyM, c.removedM ) ^
					 std::rotl( uint64_t( std::bit_cast<uint32_t>( 1.f - c.open ) ), 13 );
		}
		return shape ^ std::rotl( flow, 27 );
	}
	void links() {
		for ( int i = 0; i < size_; ++i ) {
			Grid& a = grid_[i];
			a.left = a.right = a.bottom = a.top = -1;
			for ( int j = 0; j < size_; ++j ) {
				const Grid& b = grid_[j];
				if ( i == j || a.box.condition.material != b.box.condition.material ||
					 a.box.condition.surfacePa != b.box.condition.surfacePa ||
					 a.box.densityKgM3 != b.box.densityKgM3 || a.box.lowCm.z != b.box.lowCm.z ||
					 a.box.highCm.z != b.box.highCm.z )
					continue;
				if ( a.box.highCm.x == b.box.lowCm.x && a.box.lowCm.y == b.box.lowCm.y &&
					 a.box.highCm.y == b.box.highCm.y && a.ny == b.ny )
					a.right = j;
				if ( a.box.highCm.y == b.box.lowCm.y && a.box.lowCm.x == b.box.lowCm.x &&
					 a.box.highCm.x == b.box.highCm.x && a.nx == b.nx )
					a.top = j;
				if ( a.box.lowCm.x == b.box.highCm.x && a.box.lowCm.y == b.box.lowCm.y &&
					 a.box.highCm.y == b.box.highCm.y && a.ny == b.ny )
					a.left = j;
				if ( a.box.lowCm.y == b.box.highCm.y && a.box.lowCm.x == b.box.lowCm.x &&
					 a.box.highCm.x == b.box.highCm.x && a.nx == b.nx )
					a.bottom = j;
			}
			a.inlets = bit( a.left ) | bit( a.bottom );
			a.neighbours = a.inlets | bit( a.right ) | bit( a.top );
			// A closed outlet must never retain the velocity from an
			// evicted neighbour. Internal faces keep their existing state.
			bool changed = false;
			const auto close = [&]( float& v, water::ViscousColumn& modes ) {
				changed |= std::bit_cast<uint32_t>( v ) != 0 || std::bit_cast<uint64_t>( modes.fast ) != 0;
				v = 0;
				modes = {};
			};
			if ( a.right < 0 )
				for ( int y = 0; y < a.ny; ++y ) {
					Cell& c = field_.state.cells[a.first + ( y + 1 ) * a.nx - 1];
					close( c.vx, c.crossX );
				}
			if ( a.top < 0 )
				for ( int x = 0; x < a.nx; ++x ) {
					Cell& c = field_.state.cells[a.first + ( a.ny - 1 ) * a.nx + x];
					close( c.vy, c.crossY );
				}
			if ( changed && !a.active )
				a.idleDigest = cellDigest( a );
		}
		// Hydraulic connectivity includes covered and current-bearing
		// water. Only an entirely uniform, quiet component can skip flux.
		uint64_t remaining = size_ == maxBoxes ? ~uint64_t{} : bit( size_ ) - 1;
		while ( remaining ) {
			uint64_t group = 0, todo = bit( std::countr_zero( remaining ) );
			while ( todo ) {
				const int i = std::countr_zero( todo );
				group |= bit( i );
				todo = ( ( todo & ( todo - 1 ) ) | grid_[i].neighbours ) & ~group;
			}
			visit( group, [&]( Grid& g ) { g.connected = group; } );
			remaining &= ~group;
		}
	}
	int west( const Grid& g, int y ) const {
		if ( g.left < 0 )
			return -1;
		const Grid& n = grid_[g.left];
		return n.first + ( y + 1 ) * n.nx - 1;
	}
	int south( const Grid& g, int x ) const {
		if ( g.bottom < 0 )
			return -1;
		const Grid& n = grid_[g.bottom];
		return n.first + ( n.ny - 1 ) * n.nx + x;
	}
	static constexpr uint32_t blockedNode = 1u << 31, clearNode = 1u << 30, packedNode = ( 1u << 24 ) - 1;
	static constexpr float maxFetchM = 6.3f;
	template <bool initialize> void advanceWind( V3 gravityMps2 ) {
		visit( ( forcing_ | swell_ ) & owners_, [&]( Grid& g ) {
			g.wind.advance<initialize>( basis_, g.box, g.depth, std::max( 0.f, -gravityMps2.z ), air_,
										response( g ) );
			advanceGravity<initialize>( g, gravityMps2 );
			g.incident.advance<initialize>( g.wind, basis_, g.box, response( g ), g.depth );
			if ( g.wind.modes && !g.wind.started )
				g.wind.started = revision_;
			visit( g.members & ~bit( g ), [&]( Grid& n ) {
				n.wind = g.wind;
				n.gravity = g.gravity;
				n.incident = g.incident;
			} );
			if ( g.wind.modes || g.gravity.modes )
				swell_ |= g.members;
			else {
				swell_ &= ~g.members;
				// If no carrier survives at constant input, no further
				// advances are needed until weather or gravity changes.
				forcing_ &= ~bit( g );
			}
		} );
	}
	void updateForcing() {
		prepareTraction();
		forcing_ = 0;
		visit( owners_, [&]( Grid& g ) {
			if ( basis_.supported( g.depth, air_ - g.box.currentMps.xy, response( g ) ) )
				forcing_ |= bit( g );
		} );
	}
	bool sameCarrier( const Grid& g, int adjacent ) const {
		return adjacent >= 0 && simd_all( g.box.currentMps.xy == grid_[adjacent].box.currentMps.xy );
	}
	// Follow equal-depth links, stopping at shelter, a closed bank or a
	// jump in current. Cache this only when the streamed shape changes.
	float fetch( const Grid& g, int x, int y, int sx, int sy ) const {
		const Grid* r = &g;
		float length = 0;
		for ( int steps = 0; steps < 32 && length < maxFetchM; ++steps ) {
			if ( sx < 0 && !x ) {
				r = &grid_[r->left];
				x = r->nx;
			}
			if ( sx > 0 && x == r->nx ) {
				r = &grid_[r->right];
				x = 0;
			}
			if ( sy < 0 && !y ) {
				r = &grid_[r->bottom];
				y = r->ny;
			}
			if ( sy > 0 && y == r->ny ) {
				r = &grid_[r->top];
				y = 0;
			}
			x += sx;
			y += sy;
			length += sx ? r->dx : r->dy;
			if ( !( field_.state.exposure[r->node( x, y )] & clearNode ) )
				break;
		}
		return length;
	}
	// One carrier solve per exposed connected water mass with uniform
	// depth and current. The lowest ID owns a stable span. A retained
	// bank can seed several newly visible reaches in either direction.
	void windGroups() {
		owners_ = 0;
		uint64_t pending = exposed_;
		while ( pending ) {
			const int root = std::countr_zero( pending );
			uint64_t queued = bit( root ), members = 0;
			int donor = root;
			while ( queued ) {
				const int index = std::countr_zero( queued );
				const Grid& g = grid_[index];
				queued &= queued - 1;
				members |= bit( index );
				pending &= ~bit( index );
				if ( g.wind.total + g.gravity.sea.state.variance >
					 grid_[donor].wind.total + grid_[donor].gravity.sea.state.variance )
					donor = index;
				visit( g.neighbours & pending, [&]( Grid& n ) {
					if ( simd_all( g.box.currentMps.xy == n.box.currentMps.xy ) )
						queued |= bit( n );
				} );
			}
			Grid& owner = grid_[root];
			owner.members = members;
			owners_ |= bit( root );
			if ( grid_[donor].wind.modes || grid_[donor].gravity.modes ) {
				owner.gravity = grid_[donor].gravity;
				owner.incident = grid_[donor].incident;
				const auto wind = grid_[donor].wind;
				visit( members, [&]( Grid& n ) { n.wind = wind; } );
				swell_ |= members;
			}
		}
	}
	void updateExposure() {
		exposed_ = swell_ = 0;
		auto& mask = field_.state.exposure;
		for ( int i = 0; i < size_; ++i ) {
			Grid& g = grid_[i];
			if ( basis_.k[0] * g.depth < 1.f )
				continue;
			const bool l = sameCarrier( g, g.left ), r = sameCarrier( g, g.right ),
					   b = sameCarrier( g, g.bottom ), t = sameCarrier( g, g.top );
			for ( int y = 0; y <= g.ny; ++y )
				for ( int x = 0; x <= g.nx; ++x ) {
					uint32_t& m = mask[g.node( x, y )];
					if ( m & blockedNode )
						continue;
					m = ( x || l ) && ( x < g.nx || r ) && ( y || b ) && ( y < g.ny || t ) ? clearNode : 0;
					if ( m )
						exposed_ |= bit( i );
				}
		}
		// A sheltered chart can transmit support from an adjacent
		// exposed one. Isolated roofs have no seed and remain asleep.
		uint64_t pending = exposed_;
		while ( pending ) {
			const Grid& source = grid_[std::countr_zero( pending )];
			pending &= pending - 1;
			visit( source.neighbours & ~exposed_, [&]( Grid& to ) {
				if ( simd_all( source.box.currentMps.xy == to.box.currentMps.xy ) ) {
					pending |= bit( to );
					exposed_ |= bit( to );
				}
			} );
		}
		windGroups();
		for ( int i = 0; i < size_; ++i ) {
			Grid& g = grid_[i];
			if ( !( exposed_ & bit( i ) ) ) {
				g.wind = {};
				g.windDigest = 0;
				g.incident = {};
				continue;
			}
			uint64_t hash = 0;
			for ( int y = 0; y <= g.ny; ++y )
				for ( int x = 0; x <= g.nx; ++x ) {
					uint32_t& m = mask[g.node( x, y )];
					if ( m & clearNode ) {
						const float distances[] = { fetch( g, x, y, -1, 0 ), fetch( g, x, y, 1, 0 ),
													fetch( g, x, y, 0, -1 ), fetch( g, x, y, 0, 1 ) };
						const float bank = water::ramp( 0, response().bankFeatherM,
														*std::min_element( distances, distances + 4 ) );
						for ( int side = 0; side < 4; ++side ) {
							const float reach = std::min( maxFetchM, distances[side] );
							const float power = -std::expm1( -reach / response().windFetchM ) * bank * bank;
							m |= uint32_t( 63.f * power + .5f ) << ( 6 * side );
						}
					}
					hash = ( hash ^ ( m & ~water::waveCutMask ) ) * 1099511628211ull;
				}
			g.windDigest = hash;
		}
		prepareGravity();
		updateForcing();
	}

	// Vertical volume input over the actually exposed area. Per-cell
	// coverage is sampled on stream or cover events, never per drop.
	template <class Test> static uint16_t visibility( const Grid& g, int x, int y, Test clear ) {
		uint16_t mask = 0;
		constexpr int n = water::rainSubcells;
		for ( int row = 0; row < n; ++row )
			for ( int col = 0; col < n; ++col ) {
				const float px = g.box.lowCm.x + ( x + ( col + .5f ) / n ) * ( 100.f * g.dx );
				const float py = g.box.lowCm.y + ( y + ( row + .5f ) / n ) * ( 100.f * g.dy );
				if ( clear( V3{ px, py, g.box.highCm.z } ) )
					mask |= uint16_t( 1u << ( row * n + col ) );
			}
		return mask;
	}
	void catchment() {
		auto& input = rainfall_;
		input.open = input.visible = 0;
		for ( int i = 0; i < size_; ++i ) {
			Grid& g = grid_[i];
			uint64_t above = 0;
			for ( int j = 0; j < size_; ++j ) {
				const auto& b = grid_[j].box;
				if ( b.highCm.z > g.box.highCm.z && simd_all( b.lowCm.xy < g.box.highCm.xy ) &&
					 simd_all( b.highCm.xy > g.box.lowCm.xy ) )
					above |= bit( j );
			}
			g.openSamples = 0;
			g.exposedM2 = 0;
			g.pool.skySite = -1;
			for ( auto& bay : g.bays.open ) {
				bay.exposedM2 = 0.;
				bay.skySite = -1;
			}
			uint64_t hash = 0;
			for ( int y = 0; y < g.ny; ++y )
				for ( int x = 0; x < g.nx; ++x ) {
					const int index = g.first + y * g.nx + x;
					auto& mask = field_.state.cover[index];
					const uint16_t screen = uint16_t( mask );
					auto& sky = field_.state.cells[index].sky;
					const uint16_t previous = sky;
					sky = screen;
					if ( above && sky )
						sky &= visibility( g, x, y, [&]( V3 p ) {
							for ( auto m = above; m; m &= m - 1 ) {
								const auto& b = grid_[std::countr_zero( m )].box;
								if ( simd_all( p.xy >= b.lowCm.xy ) && simd_all( p.xy <= b.highCm.xy ) )
									return false;
							}
							return true;
						} );
					if ( g.aperture && g.aperture->covered > 0. ) {
						const int j = index - g.first;
						sky &= g.aperture->cells[j].sky;
						const auto& c = field_.state.cells[index];
						g.exposedM2 += openAreaM2( g, c ) * exposedFraction( g, c, j );
					}
					if ( ( sky & ~previous ) && g.rain.variance > 0 ) {
						g.openingUntil = input.clock + water::rainIntervals;
						mask = ( g.openingUntil << 16 ) | screen;
					}
					g.openSamples += std::popcount( sky );
					if ( sky && ( g.pool.skySite < 0 || g.bays.split() ) ) {
						const auto& c = field_.state.cells[index];
						if ( c.open > 0.f ) {
							const int j = index - g.first;
							const double a = openAreaM2( g, c ) * exposedFraction( g, c, j );
							if ( a > 0. ) {
								if ( g.pool.skySite < 0 )
									g.pool.skySite = j;
								if ( g.bays.split() ) {
									auto& bay = g.bays.of( j );
									bay.exposedM2 += a;
									if ( bay.skySite < 0 )
										bay.skySite = j;
								}
							}
						}
					}
					hash = ( ( hash ^ mask ) * 1099511628211ull ^ sky ) * 1099511628211ull;
				}
			if ( !g.aperture || g.aperture->covered == 0. )
				g.exposedM2 = g.area() * g.openSamples / ( water::rainSubcells * water::rainSubcells );
			g.skyDigest = hash;
			if ( g.openSamples )
				input.open |= bit( i );
			else
				g.rain.reset();
			if ( g.rain.variance > 0 )
				input.visible |= bit( i );
		}
		prepareTraction();
	}
	void rainBands() {
		if ( !rainfall_.owns )
			return;
		rainfall_.project( gravity_ );
		for ( int i = 0; i < size_; ++i ) {
			Grid& g = grid_[i];
			g.rain.band = water::RainBand::make( g.depth, std::max( 0.f, -gravity_.z ), g.box.densityKgM3,
												 response( g ) );
		}
	}
	static double receivingM2( const Grid& g ) { return g.exposedM2; }
	double extraDepthM( const Grid& g ) const {
		return g.pool.rimM > 0. ? g.pool.rimM - g.depth
								: double( std::min( response().retentionDepthM, g.depth ) );
	}
	double retainRain( Grid& g, double offered, Supply source, const water::Bays::Bay* bay = nullptr,
					   int site = -1 ) {
		const double accepted =
			std::min( offered, bay ? bay->freeM3( g.depth, extraDepthM( g ) ) : stockOf( g ).freeM3 );
		const double rejected = offered - accepted;
		g.rainM3 += accepted;
		g.runoffM3 += rejected;
		if ( source == Supply::Precipitation )
			g.pool.rejectedRainM3 += rejected;
		else
			g.pool.rejectedArrivalM3 += rejected;
		if ( rejected > 0. && registry_.sink ) {
			if ( site < 0 )
				site = bay ? bay->skySite : g.pool.skySite;
			registry_.sink->rejected(
				{ g.box.id, site, offered, accepted, rejected, source, 0, Refusal::Capacity } );
		}
		return accepted;
	}
	// The constant mode commutes with a still-water pressure solve. Keep it
	// in double precision until a local source, changed boundary, current,
	// wake threshold or neighbouring solve needs explicit cell values.
	void expandUniform( Grid& g ) {
		for ( int j = g.first; j < g.first + g.count(); ++j ) {
			Cell& c = field_.state.cells[j];
			if ( c.open == 0 )
				continue;
			const double exact = double( c.rise ) + g.uniformM;
			c.rise = float( exact );
			c.exchange += exact - c.rise;
		}
		g.peakCm = g.boundCm();
		g.wakeOffset += float( g.uniformM );
		g.uniformM = 0;
		rainfall_.uniform &= ~bit( g );
		if ( !g.active )
			g.idleDigest = cellDigest( g );
	}
	void advanceRain() {
		visit( rainfall_.uniform, [&]( Grid& g ) { g.uniformSupplyM = 0; } );
		auto& input = rainfall_;
		const uint64_t work = input.receiving() | input.visible;
		if ( !work && !( input.uniform && active_ ) )
			return;
		// A per-reach proposal carries the added depth over fully exposed
		// subcells. Commit only after all adjacent reaches have proposed.
		std::array<double, maxBoxes> amount{};
		uint64_t eligible = 0, supply = 0;
		if ( work ) {
			auto& record = input.recent[input.clock % water::rainIntervals];
			const float old = record;
			record = input.incident;
			++input.clock;
			input.visible = 0;
			visit( work, [&]( Grid& g ) {
				if ( input.incident > 0 ) {
					const double offered =
						receivingM2( g ) * input.incident / ( SimulationHz * double( g.box.densityKgM3 ) );
					g.incidentM3 += offered;
					if ( g.bays.split() ) {
						const double incidentM =
							input.incident / ( SimulationHz * double( g.box.densityKgM3 ) );
						for ( auto& bay : g.bays.open ) {
							const double a = bay.exposedM2;
							const double paid =
								a > 0. ? retainRain( g, incidentM * a, Supply::Precipitation, &bay ) : 0.;
							bay.rainDepthM = paid > 0. ? paid / a : 0.;
							if ( paid > 0. )
								supply |= bit( g );
						}
					} else {
						const double accepted = retainRain( g, offered, Supply::Precipitation );
						if ( accepted > 0 ) {
							supply |= bit( g );
							double& height = amount[&g - grid_.data()];
							height = accepted / receivingM2( g );
							if ( ( !g.aperture || g.aperture->covered == 0. ) && accepted == offered &&
								 !g.active && g.hasLiquid && !g.depressed && g.openSamples == 16u * g.count() &&
								 simd_all( g.box.currentMps.xy == 0.f ) && simd_all( gravity_.xy == 0.f ) &&
								 g.wakeOffset + g.uniformM + height < .0005 )
								eligible |= bit( g );
						}
					}
				}
				g.rain.advance( input.incident, old, response( g ) );
				if ( g.rain.variance > 0 )
					input.visible |= bit( g );
			} );
		}
		visit( supply, [&]( Grid& g ) {
			const double height = amount[&g - grid_.data()];
			if ( !( g.connected & ~eligible ) ) {
				g.uniformM += height;
				g.pool.held.add( height * storageM2( g ) );
				g.uniformSupplyM += height;
				if ( auto* sink = registry_.sink )
					sink->receive( Exchange{ g.box.id, -1, height, height * storageM2( g ), false,
											 Supply::Precipitation } );
				input.uniform |= bit( g );
				return;
			}
			for ( int j = g.first; j < g.first + g.count(); ++j ) {
				Cell& c = field_.state.cells[j];
				const double here =
					g.bays.split() ? ( c.open > 0.f ? g.bays.of( j - g.first ).rainDepthM : 0. ) : height;
				commitExchange( g, c, here * exposedFraction( g, c, j - g.first ), false,
								Supply::Precipitation );
			}
			activate( g );
		} );
		if ( active_ )
			visit( input.uniform, [&]( Grid& g ) {
				if ( g.connected & active_ )
					expandUniform( g );
			} );
	}

	water::IncidentSignal incidentSignal( const Grid& g ) const {
		return { g.incident, g.wind, basis_, incidentFetch_ };
	}
	V4 exposure( const Grid& g, V2 uv ) const {
		// Round the inclusive high edge the same way as fluidWind.
		if ( uv.x >= g.nx - .0001f )
			uv.x = float( g.nx );
		if ( uv.y >= g.ny - .0001f )
			uv.y = float( g.ny );
		const int x = std::clamp( int( uv.x ), 0, g.nx - 1 ), y = std::clamp( int( uv.y ), 0, g.ny - 1 );
		const auto node = [&]( int a, int b ) {
			const auto address = g.node( a, b );
			const uint32_t direct = field_.state.exposure[address];
			const uint32_t v = ( direct & blockedNode )
								   ? incidentSignal( g ).code( field_.state.gravityFetch[address] )
								   : direct;
			V4 ways{};
			for ( int j = 0; j < 4; ++j )
				ways[j] = float( ( v >> ( 6 * j ) ) & 63u );
			return ways;
		};
		const float u = std::clamp( uv.x - x, 0.f, 1.f ), v = std::clamp( uv.y - y, 0.f, 1.f );
		const auto lower = node( x, y ) * ( 1.f - u ) + node( x + 1, y ) * u;
		const auto upper = node( x, y + 1 ) * ( 1.f - u ) + node( x + 1, y + 1 ) * u;
		return lower * ( 1.f - v ) + upper * v;
	}
	V4 carrier( const Grid& g, int i ) const {
		return g.wind.wave( basis_, i, originXcm_ + g.box.lowCm.x, originYcm_ + g.box.lowCm.y );
	}
	V2 anchor( const Grid& g, int i ) const {
		return g.wind.anchor( basis_, i, originXcm_ + g.box.lowCm.x, originYcm_ + g.box.lowCm.y );
	}
	int column( V3 p, float margin = 0.f ) const {
		int index = -1;
		float best = 1.e8f;
		for ( int i = 0; i < size_; ++i ) {
			const FluidBox& b = grid_[i].box;
			if ( p.x < b.lowCm.x || p.y < b.lowCm.y || p.x > b.highCm.x || p.y > b.highCm.y ||
				 p.z + margin < b.lowCm.z )
				continue;
			const float distance = std::abs( p.z - b.highCm.z );
			if ( distance < best ) {
				index = i;
				best = distance;
			}
		}
		return index;
	}
	V4 at( const Grid& g, int x, int y ) const {
		const int i = g.first + y * g.nx + x;
		const Cell& c = field_.state.cells[i];
		if ( c.open == 0 || ( !c.hadLiquid && g.uniformM == 0 ) )
			return V4{ 0, 0, 0, -g.depth };
		const int a = x ? i - 1 : west( g, y ), b = y ? i - g.nx : south( g, x );
		const float vx = .5f * ( c.vx + ( a >= 0 ? field_.state.cells[a].vx : 0.f ) );
		const float vy = .5f * ( c.vy + ( b >= 0 ? field_.state.cells[b].vy : 0.f ) );
		if ( g.aperture && g.aperture->cuts ) {
			const auto westOpen =
				x ? gateAt( g, i - g.first - 1, false ).open
				  : ( a >= 0 ? gateAt( grid_[g.left], a - grid_[g.left].first, false ).open
							 : ( g.aperture->west.empty() ? 1.f : 1.f - g.aperture->west[y].blocked ) );
			const auto southOpen =
				y ? gateAt( g, i - g.first - g.nx, true ).open
				  : ( b >= 0 ? gateAt( grid_[g.bottom], b - grid_[g.bottom].first, true ).open
							 : ( g.aperture->south.empty() ? 1.f : 1.f - g.aperture->south[x].blocked ) );
			const auto& q = g.aperture->cells[i - g.first];
			const float ex = x + 1 < g.nx || g.right >= 0 ? q.east.open : 1.f - q.east.blocked;
			const float ny = y + 1 < g.ny || g.top >= 0 ? q.north.open : 1.f - q.north.blocked;
			V3 current = g.box.currentMps;
			current.x = .5f * ( ex * ( current.x + c.vx ) +
								westOpen * ( current.x + ( a >= 0 ? field_.state.cells[a].vx : 0.f ) ) );
			current.y = .5f * ( ny * ( current.y + c.vy ) +
								southOpen * ( current.y + ( b >= 0 ? field_.state.cells[b].vy : 0.f ) ) );
			if ( g.currentBase >= 0 )
				current += meanCurrent( g, i - g.first );
			return simd_make_float4( current, c.head() + float( g.uniformM ) );
		}
		return simd_make_float4( meanCurrent( g, i - g.first ) + V3{ vx, vy, 0 },
								 c.head() + float( g.uniformM ) );
	}
	template <class Visit = std::nullptr_t>
	FluidSample query( const Grid& g, V3 p, Visit visible = nullptr ) const {
		if ( insideWall( g, p ) )
			return {};
		const float fx = g.x( p.x ), fy = g.y( p.y );
		const float x = std::clamp( fx, 0.f, float( g.nx - 1 ) );
		const float y = std::clamp( fy, 0.f, float( g.ny - 1 ) );
		const int ix = int( x ), iy = int( y ), i = std::min( ix + 1, g.nx - 1 ),
				  j = std::min( iy + 1, g.ny - 1 );
		const float tx = x - ix, ty = y - iy;
		const auto row = [&]( const Grid& region, int y ) {
			const V4 left = at( region, ix, y );
			return left + tx * ( at( region, i, y ) - left );
		};
		const auto col = [&]( const Grid& region, int x ) {
			const V4 bottom = at( region, x, iy );
			return bottom + ty * ( at( region, x, j ) - bottom );
		};
		V4 s = row( g, iy );
		s += ty * ( row( g, j ) - s );
		// Continue the height and velocity interpolants through open
		// boundaries using the physical distance between sample centres.
		const int horizontal = fx < x ? g.left : ( fx > x ? g.right : -1 );
		const int vertical = fy < y ? g.bottom : ( fy > y ? g.top : -1 );
		if ( horizontal >= 0 ) {
			const Grid& n = grid_[horizontal];
			const float t = 2.f * std::abs( fx - x ) * g.dx / ( g.dx + n.dx );
			s += t * ( col( n, fx < x ? n.nx - 1 : 0 ) - s );
		}
		if ( vertical >= 0 ) {
			const Grid& n = grid_[vertical];
			const float t = 2.f * std::abs( fy - y ) * g.dy / ( g.dy + n.dy );
			s += t * ( row( n, fy < y ? n.ny - 1 : 0 ) - s );
		}
		// A two-by-two interpolant may otherwise see through a thin
		// baffle or a linked reach's hull. Restrict only the affected
		// stencils and preserve weights on every clear stencil.
		if ( g.aperture ) {
			const auto edge = [&]( int u, int v ) {
				const auto& site = g.aperture->cells[v * g.nx + u];
				return site.edge || site.open == 0;
			};
			if ( horizontal >= 0 || vertical >= 0 || edge( ix, iy ) || edge( i, iy ) || edge( ix, j ) ||
				 edge( i, j ) ) {
				const float h =
					horizontal < 0 ? 0.f : 2.f * std::abs( fx - x ) * g.dx / ( g.dx + grid_[horizontal].dx );
				const float v =
					vertical < 0 ? 0.f : 2.f * std::abs( fy - y ) * g.dy / ( g.dy + grid_[vertical].dy );
				const float residual = ( 1.f - h ) * ( 1.f - v );
				V4 values{};
				float total = 0.f;
				bool removed = false;
				const auto add = [&]( const Grid& tile, int u, int w, float k ) {
					if ( k <= 0.f )
						return;
					if ( !supported( g, tile, p, u, w ) ) {
						removed = true;
						return;
					}
					if constexpr ( !std::is_same_v<Visit, std::nullptr_t> )
						visible( tile, u, w, k );
					values += k * at( tile, u, w );
					total += k;
				};
				add( g, ix, iy, residual * ( 1.f - tx ) * ( 1.f - ty ) );
				add( g, i, iy, residual * tx * ( 1.f - ty ) );
				add( g, ix, j, residual * ( 1.f - tx ) * ty );
				add( g, i, j, residual * tx * ty );
				if ( h > 0 ) {
					const auto& n = grid_[horizontal];
					const int u = fx < x ? n.nx - 1 : 0;
					add( n, u, iy, h * ( 1.f - v ) * ( 1.f - ty ) );
					add( n, u, j, h * ( 1.f - v ) * ty );
				}
				if ( v > 0 ) {
					const auto& n = grid_[vertical];
					const int w = fy < y ? n.ny - 1 : 0;
					add( n, ix, w, v * ( 1.f - tx ) );
					add( n, i, w, v * tx );
				}
				if ( removed ) {
					if ( !( total > 0.f ) )
						return {};
					s = values / total;
				}
			}
		}

		const float surface =
			s.w <= -g.depth ? g.box.lowCm.z : std::max( g.box.lowCm.z, g.box.highCm.z + 100.f * s.w );
		const auto& local = localAt( g, p );
		if ( !local.rho )
			return g.liquidState.sample( g.box, p, surface, s.xyz, std::max( 0.f, -gravity_.z ) );
		auto result =
			local.apply( g.liquidState ).sample( g.box, p, surface, s.xyz, std::max( 0.f, -gravity_.z ) );
		result.salinityGkg = local.salinity;
		return result;
	}

	struct Crossing {
		int index = -1;
		FluidSample sample{};
		water::Passage path{};
	};
	static bool insideAxis( float x, float lo, float hi, int left, int right ) {
		return ( x > lo || ( x == lo && left >= 0 ) ) && ( x < hi || ( x == hi && right >= 0 ) );
	}
	bool inPlan( const Grid& g, V3 p ) const {
		const auto& b = g.box;
		if ( !insideAxis( p.x, b.lowCm.x, b.highCm.x, g.left, g.right ) ||
			 !insideAxis( p.y, b.lowCm.y, b.highCm.y, g.bottom, g.top ) )
			return false;
		// At an exact corner both orthogonal mouths must also communicate
		// with the diagonal. Two sides alone still leave a dry quadrant.
		const int horizontal = p.x == b.lowCm.x ? g.left : ( p.x == b.highCm.x ? g.right : -1 );
		const int vertical = p.y == b.lowCm.y ? g.bottom : ( p.y == b.highCm.y ? g.top : -1 );
		if ( horizontal < 0 || vertical < 0 )
			return true;
		const auto& x = grid_[horizontal];
		const auto& y = grid_[vertical];
		const int corner = p.y == b.lowCm.y ? x.bottom : x.top;
		return corner >= 0 && corner == ( p.x == b.lowCm.x ? y.left : y.right );
	}
	static bool covers( const Grid& g, V3 p ) {
		return simd_all( p.xy >= g.box.lowCm.xy ) && simd_all( p.xy <= g.box.highCm.xy );
	}
	int supportAt( int i, V3 p ) const {
		const auto& g = grid_[i];
		if ( !covers( g, p ) )
			for ( uint64_t m = g.connected & ~bit( i ); m; m &= m - 1 ) {
				const int j = std::countr_zero( m );
				if ( covers( grid_[j], p ) )
					return j;
			}
		return i;
	}
	// Extend only through physically intersected cells. A horizontal
	// neighbour and a vertical neighbour need not fill the diagonal.
	bool clipPlan( const Grid& g, V3 a, V3 d, bool strict, water::Interval& xy ) const {
		const auto& b = g.box;
		if ( strict && d.x == 0 && d.y == 0 )
			return inPlan( g, a );
		if ( strict && ( ( d.x == 0 && !insideAxis( a.x, b.lowCm.x, b.highCm.x, g.left, g.right ) ) ||
						 ( d.y == 0 && !insideAxis( a.y, b.lowCm.y, b.highCm.y, g.bottom, g.top ) ) ) )
			return false;
		return xy.clip( a.x, d.x, b.lowCm.x, b.highCm.x ) && xy.clip( a.y, d.y, b.lowCm.y, b.highCm.y );
	}
	void extendPlan( uint64_t candidates, V3 a, V3 d, bool strict, water::Interval& xy ) const {
		// Revisit a disjoint interval only when a common edge can join
		// it. The hot path wholly inside one box never visits this loop.
		while ( candidates && ( xy.begin > 0 || xy.end < 1 ) ) {
			bool grown = false;
			for ( uint64_t left = candidates; left; left &= left - 1 ) {
				const int j = std::countr_zero( left );
				water::Interval part;
				if ( clipPlan( grid_[j], a, d, strict, part ) ) {
					if ( xy.end < part.begin || part.end < xy.begin )
						continue;
					xy.begin = std::min( xy.begin, part.begin );
					xy.end = std::max( xy.end, part.end );
					grown = true;
				}
				candidates &= ~bit( j );
			}
			if ( !grown )
				break;
		}
	}

	// A body can traverse a shallow domain between two dry endpoints.
	// Clip in time before measuring draft or resistance. Connected mouths
	// share the same pressure solve so never split a load at that seam.
	bool crossing( const Body& pose, V3 to, Crossing& out, bool strict = false ) const {
		if ( !size_ )
			return false;
		const V3 a = pose.positionCm, delta = to - a, mid = a + .5f * delta;
		const float extent = water::verticalRadiusCm( pose );
		const V3 low = simd_min( a, to ), high = simd_max( a, to );
		float best = std::numeric_limits<float>::max();
		for ( int i = 0; i < size_; ++i ) {
			const Grid& g = grid_[i];
			const auto& b = g.box;
			if ( high.z + extent <= b.lowCm.z || simd_any( low.xy > b.highCm.xy ) ||
				 simd_any( high.xy < b.lowCm.xy ) )
				continue;
			const bool contains = covers( g, mid );
			water::Interval xy;
			if ( !clipPlan( g, a, delta, strict, xy ) )
				continue;
			const float score = ( contains ? 0.f : 1.e7f ) + std::abs( mid.z - b.highCm.z );
			if ( score >= best )
				continue;
			extendPlan( g.connected & ~bit( i ), a, delta, strict, xy );
			const V3 centre = a + delta * xy.mid();
			const int at = supportAt( i, centre );
			const auto s = query( grid_[at], centre );
			if ( !s.valid )
				continue;
			if ( low.z - extent >= s.surfaceCm )
				continue;
			water::Passage path;
			if ( !path.measure( pose, to, s.surfaceCm, b.lowCm.z, xy ) )
				continue;
			// A short wet interval can lie many reaches away from the
			// full-segment midpoint. Route the footprint to its own reach.
			const int support = supportAt( at, path.centreCm );
			if ( insideWall( grid_[support], path.centreCm ) )
				continue;
			out = { support, s, path };
			// Keep the plane used for clipping. Sample flow at the volume
			// centroid, which can cross a shear layer during entry or exit.
			if ( simd_any( centre.xy != path.centreCm.xy ) )
				out.sample.currentMps = query( grid_[support], path.centreCm ).currentMps;
			best = score;
		}
		return out.index >= 0;
	}

	struct DrivePath {
		Body probe{};
		Crossing crossing{};
		float endFraction{};
		int endIndex = -1;
		bool nearby{};
	};
	// Instantaneous exclusion is measured at the actual endpoint,
	// separately from the interval pressure sample. A free surface or
	// bed tangent has zero displaced volume. Shared sides remain open.
	float endpoint( V3 p, float radius, int& at, bool& nearby ) const {
		at = column( p, radius );
		if ( at < 0 )
			return 0;
		const auto& g = grid_[at];
		const auto s = query( g, p );
		if ( !s.valid )
			return 0;
		nearby = s.depthCm >= -radius - 3000.f * SimulationTick;
		if ( !( s.depthCm > -radius && p.z + radius > g.box.lowCm.z ) || !inPlan( g, p ) )
			return 0;
		return water::sphereSlab( radius, double( g.box.lowCm.z ) - p.z, double( s.surfaceCm ) - p.z, .01 )
			.fraction;
	}
	water::Transit trace( V3 from, V3 to, float radius, bool remember, DrivePath& load ) const {
		if ( !within( from, 1.e7f ) || !within( to, 1.e7f ) || !( radius > 0 && radius <= 2.e5f ) )
			return { water::TransitState::Invalid };
		if ( !size_ )
			return {};
		auto& probe = load.probe;
		probe.positionCm = from;
		probe.shape = { Geometry::Sphere, { radius, radius, radius } };
		auto& c = load.crossing;
		const bool touched = crossing( probe, to, c, true );
		if ( remember || ( touched && c.path.occupied.end == 1 ) )
			load.endFraction = endpoint( to, radius, load.endIndex, load.nearby );
		if ( !touched )
			return {};
		const auto interval = c.path.occupied;
		const bool ends = interval.end == 1 && load.endFraction > 0;
		if ( !ends )
			load.endFraction = 0;
		int ignore;
		bool close;
		const bool starts = interval.begin == 0 &&
							( simd_all( from == to ) ? ends : endpoint( from, radius, ignore, close ) > 0 );
		return {
			water::TransitState::Wet, grid_[c.index].box.id, interval.begin, interval.end, c.path.mean.fraction,
			c.path.centreCm,		  c.sample.currentMps,	 starts,		 ends };
	}

	// Pending impulses have the capillary ceiling until the next
	// solver step. In a contest, rank at the latest known gravity.
	// Propagation still uses the actual gravity of the receiving step.
	float pressureRank( const Grid& g, const Packet& w ) const {
		float a = w.amplitudeCm;
		if ( w.limitCm > 0 ) {
			const auto q = water::dispersion( 100 * w.kPerCm, g.depth, std::max( 0.f, -gravity_.z ),
											  g.box.densityKgM3, response( g ) );
			if ( !( q.restoringPerS > 0 ) )
				return 0;
			const float entering = std::min( w.limitCm, std::abs( w.speedCmS ) / q.restoringPerS );
			a = w.radiusCm > 0 ? std::max( a, entering ) : entering;
		}
		return water::packetSlopeAreaCm2( w.kPerCm, w.radiusCm, a );
	}

	// Retain sub-cell gravity-capillary rings separately. This band has
	// zero mean by construction in the volume solver. Its detail affects
	// normals only. Suppress redundant samples along a continuous stroke.
	void ring( Grid& g, V3 p, float radiusCm, V3 momentum ) {
		const float impact = std::abs( momentum.z ) + response().tangentialImpact * simd_length( momentum.xy );
		if ( impact < .000002f )
			return;
		const float waveCm =
			std::clamp( 2.f * radiusCm, response().minimumWavelengthCm, response().maximumWavelengthCm );
		const float k = 2.f * std::numbers::pi_v<float> / waveCm;
		const float below = std::max( 0.f, g.box.highCm.z - p.z - radiusCm );
		// Linear response to a surface pressure impulse. Replace the
		// spectral integral by one mode over the packet support disc.
		const float scale = 100.f * k;
		const float envelope = 1.f / ( water::radialWidth * scale );
		const float area = std::numbers::pi_v<float> * envelope * envelope;
		const float t = std::tanh( scale * g.depth );
		// A capillary-only upper bound rejects invisible signals before admission.
		// Resolve at the actual gravity when the first step arrives.
		const float attenuation = std::exp( -k * below );
		const float ceiling = attenuation * std::min( response().amplitudePerWavelength * waveCm,
													  ( 100.f * response().amplitudePerDepth ) * g.depth );
		const float speed =
			std::copysign( 100.f * scale * t * impact * attenuation / ( g.box.densityKgM3 * area ),
						   momentum.z > 0.f ? 1.f : -1.f );
		const float minimumOmega =
			std::sqrt( scale * t * response( g ).tensionNm * scale * scale / g.box.densityKgM3 );
		const float a = std::min( ceiling, std::abs( speed ) / minimumOmega );
		if ( k * a < .0008f )
			return;
		const V2 at = p.xy - g.box.lowCm.xy;
		Packet* slot = nullptr;
		for ( Packet& w : g.packets ) {
			if ( !( w.amplitudeCm > 0 ) ) {
				if ( !slot )
					slot = &w;
				continue;
			}
			// Suppress repeated samples of the same stroke only.
			// A short drop is not the start of a longer pressure wave.
			if ( w.kPerCm == k && w.radiusCm < .4f * waveCm &&
				 std::signbit( w.speedCmS ) == std::signbit( speed ) &&
				 simd_distance_squared( at, w.centreCm ) < .16f * waveCm * waveCm ) {
				if ( a >= w.amplitudeCm && ( w.limitCm == 0 || std::abs( speed ) > std::abs( w.speedCmS ) ) ) {
					w.speedCmS = speed;
					w.limitCm = ceiling;
					if ( w.radiusCm == 0 )
						w.amplitudeCm = a;
				}
				return;
			}
		}
		const float phase = std::copysign( .5f * std::numbers::pi_v<float>, -speed );
		const Packet proposal{ at, 0.f, a, k, phase, speed, ceiling, at };
		if ( !slot ) {
			float rank = pressureRank( g, proposal );
			for ( Packet& w : g.packets ) {
				const float prior = pressureRank( g, w );
				if ( prior < rank ) {
					slot = &w;
					rank = prior;
				}
			}
			if ( !slot )
				return;
		}
		*slot = proposal;
		g.detail = true;
		detail_ |= bit( g );
	}

	void propagate( Grid& g, float gravity ) {
		g.detail = false;

		for ( Packet& w : g.packets ) {
			if ( w.amplitudeCm <= 0 )
				continue;
			const float k = 100.f * w.kPerCm;
			const auto wave = water::dispersion( k, g.depth, gravity, g.box.densityKgM3, response( g ) );
			if ( !( wave.restoringPerS > 0 ) ) {
				w = {};
				continue;
			}
			if ( w.limitCm > 0 ) {
				// Saturating a very strongly damped drop at v/omega would
				// inject energy near the cutoff. Bound it by the restoring work.
				const float launched = std::min( w.limitCm, std::abs( w.speedCmS ) / wave.restoringPerS );
				if ( wave.propagating() ) {
					w.amplitudeCm = w.radiusCm > 0 ? std::max( w.amplitudeCm, launched ) : launched;
				} else {
					if ( w.radiusCm == 0 ) {
						w.amplitudeCm = 0;
						w.phase = w.speedCmS < 0 ? std::numbers::pi_v<float> : 0;
					}
					w.relaxCmS = std::max( w.relaxCmS, std::abs( w.speedCmS ) );
					w.capCm = std::max( w.amplitudeCm, launched );
				}
				w.limitCm = 0;
			}
			if ( !wave.propagating() ) {
				wave.settle( w.amplitudeCm, w.relaxCmS, w.capCm, SimulationTick );
			} else {
				w.relaxCmS = w.capCm = 0;
				w.phase += std::copysign( wave.omega * SimulationTick, wave.derivativeMps );
			}
			w.centreCm += packetCurrent( g, w.centreCm ) * ( 100.f * SimulationTick );
			const float dr = 100.f * wave.groupMps * SimulationTick;
			const float r = w.radiusCm + 2.f / w.kPerCm;
			// Additional attenuation represents unresolved contamination and scattering.
			// Local relaxation already accounts for the decaying pole.
			const float loss = response( g ).detailDecayPerS + ( wave.propagating() ? wave.decayPerS : 0.f );
			w.amplitudeCm *= std::sqrt( r / ( r + dr ) ) * std::exp( -SimulationTick * loss );
			w.radiusCm += dr;
			if ( w.amplitudeCm * w.kPerCm < .0008f )
				w = {};
			else
				g.detail = true;
		}
		if ( !g.detail )
			detail_ &= ~bit( g );
	}

	// Normalize one compact footprint over all wetted cells, including
	// neighbours through open channel mouths. Weight by physical area so
	// a contact still excludes the same volume across a change in pitch.
	struct Footprint {
		Grid* grid;
		float cx, cy, rx, ry;
		double wetArea;
		int x0, x1, y0, y1;
		const Grid* source;
		int site;
		V3 point;
	};
	struct Stencil {
		Footprint pieces[5];
		int count{};
		double area{};
	};
	static float kernel( float u ) {
		const float v = std::max( 0.f, 1.f - u * u );
		return v * v;
	}
	Stencil footprint( Grid& owner, V3 p, float radiusCm ) {
		Stencil stencil;
		auto& [pieces, count, area] = stencil;
		if ( insideWall( owner, p ) )
			return {};
		const float width = .020f * radiusCm;
		float rx = std::max( 1.1f * owner.dx, width ), ry = std::max( 1.1f * owner.dy, width );
		const auto add = [&]( Grid& g ) {
			const float cx = g.x( p.x ), cy = g.y( p.y ), sx = rx / g.dx, sy = ry / g.dy;
			const int x0 = std::max( 0, int( cx - sx ) ), y0 = std::max( 0, int( cy - sy ) );
			const int x1 = std::min( g.nx - 1, int( cx + sx ) ), y1 = std::min( g.ny - 1, int( cy + sy ) );

			double wet = 0;
			int site = -1;
			for ( int y = y0; y <= y1; ++y ) {
				const float wy = kernel( ( y - cy ) / sy );
				for ( int x = x0; x <= x1; ++x ) {
					const float w = wy * kernel( ( x - cx ) / sx );
					if ( w > 0 && supported( owner, g, p, x, y ) ) {
						const int j = y * g.nx + x;
						const double a = w * openAreaM2( g, field_.state.cells[g.first + j] );
						if ( wet == 0. && a > 0. )
							site = j;
						wet += a;
					}
				}
			}
			if ( wet <= 0 )
				return;
			pieces[count++] = { &g, cx, cy, sx, sy, wet, x0, x1, y0, y1, &owner, site, p };
			area += wet;
		};
		const auto edge = [&]( int i, float distance, float& span, float pitch ) {
			if ( i < 0 || distance > span )
				return false;
			span = std::max( span, 1.1f * pitch );
			return true;
		};
		const V3 low = ( p - owner.box.lowCm ) * .01f, high = ( owner.box.highCm - p ) * .01f;
		const bool left = edge( owner.left, low.x, rx, owner.left < 0 ? 0.f : grid_[owner.left].dx );
		const bool right = edge( owner.right, high.x, rx, owner.right < 0 ? 0.f : grid_[owner.right].dx );
		const bool bottom = edge( owner.bottom, low.y, ry, owner.bottom < 0 ? 0.f : grid_[owner.bottom].dy );
		const bool top = edge( owner.top, high.y, ry, owner.top < 0 ? 0.f : grid_[owner.top].dy );
		add( owner );
		if ( left )
			add( grid_[owner.left] );
		if ( right )
			add( grid_[owner.right] );
		if ( bottom )
			add( grid_[owner.bottom] );
		if ( top )
			add( grid_[owner.top] );
		return stencil;
	}

	template <class Fn> void forFootprint( const Stencil& stencil, Fn fn ) {
		for ( int k = 0; k < stencil.count; ++k ) {
			const auto& s = stencil.pieces[k];
			Grid& g = *s.grid;
			for ( int y = s.y0; y <= s.y1; ++y ) {
				const float wy = kernel( ( y - s.cy ) / s.ry );
				for ( int x = s.x0; x <= s.x1; ++x ) {
					const float weight = wy * kernel( ( x - s.cx ) / s.rx );
					if ( weight > 0 && supported( *s.source, g, s.point, x, y ) )
						fn( g, field_.state.cells[g.first + y * g.nx + x], double( weight ) );
				}
			}
		}
	}
	static double freeDepthM( const Grid& g, const Cell& c ) {
		if ( c.open == 0 )
			return 0;
		// Leave two parts per million for the ordered uptake and spray
		// round trip. Phase change can consume the residual exactly.
		return std::max( 0., double( g.depth ) * ( 1. - 2.e-6 ) + c.rise + c.exchange + g.uniformM );
	}
	double available( const Stencil& stencil ) {
		double sum = 0;
		forFootprint( stencil, [&]( Grid& g, Cell& c, double weight ) {
			sum += weight * freeDepthM( g, c ) * openAreaM2( g, c );
		} );
		return sum;
	}
	// Positive mass enters the body, negative mass returns to the water.
	// Membership and callback order come from the rigid force solve.
	// The reservation is visible to the next callback before pressure
	// and transport begin. A debit and the return use a common support.
	void reserve( const Stencil& stencil, const water::Contact& c, double netKg, bool spray = false,
				  double rho = 0. ) {
		if ( !rho )
			rho = c.densityKgM3;
		if ( netKg == 0 )
			return;
		const double capacityKg = c.availableM3 * rho;
		if ( !std::isfinite( netKg ) || netKg > capacityKg || !c.reach || !( stencil.area > 0 ) ||
			 netKg < -1.e30 * stencil.area * rho )
			throw std::domain_error( "Rigid water exchange exceeds available volume" );
		const double uptake = netKg > 0 ? netKg / capacityKg : 0.;
		const double back = netKg < 0 ? netKg / ( rho * stencil.area ) : 0.;
		forFootprint( stencil, [&]( Grid& g, Cell& cell, double weight ) {
			const double depth = weight * ( uptake * freeDepthM( g, cell ) + back );
			commitExchange( g, cell, -depth, true, spray ? Supply::Spray : Supply::Pore );
			if ( !spray )
				g.exchangeM3 += depth * openAreaM2( g, cell );
		} );
	}

	bool deposit( Grid& owner, V3 p, float radiusCm, float volume, V3 momentum, double incomingM3 = 0,
				  bool retained = false, const Stencil* prepared = nullptr ) {
		Stencil computed;
		if ( !prepared ) {
			computed = footprint( owner, p, radiusCm );
			prepared = &computed;
		}
		const auto& [pieces, count, area] = *prepared;
		if ( !( area > 0 ) )
			return false;
		const float inv = float( 1. / area );
		if ( !retained ) {
			owner.offeredNs[0] += momentum.x;
			owner.offeredNs[1] += momentum.y;
		}
		const V3 dv = momentum * ( inv / ( owner.box.densityKgM3 * owner.depth ) );
		for ( int k = 0; k < count; ++k ) {
			const auto& [grid, cx, cy, sx, sy, wetArea, x0, x1, y0, y1, source, site, point] = pieces[k];
			Grid& g = *grid;
			if ( retained && !g.active )
				continue;
			if ( !retained ) {
				activate( g );
				g.dynamic |= volume > 0;
			}
			// A new external source adds liquid. Charge each intake by its
			// share of the footprint. Rejected supply remains outside the pool.
			double rainDepth = 0;
			const bool splitArrival = incomingM3 > 0. && g.bays.split();
			if ( splitArrival ) {
				int first = -1;
				for ( int y = y0; y <= y1; ++y ) {
					const float wy = kernel( ( y - cy ) / sy );
					for ( int x = x0; x <= x1; ++x ) {
						const float w = wy * kernel( ( x - cx ) / sx );
						if ( !( w > 0 ) || !supported( *source, g, point, x, y ) )
							continue;
						const int local = y * g.nx + x;
						const double a = w * openAreaM2( g, field_.state.cells[g.first + local] );
						if ( !( a > 0. ) )
							continue;
						auto& bay = g.bays.of( local );
						if ( bay.supportM2 == 0. ) {
							bay.impactSite = local;
							bay.next = first;
							first = g.bays.owner[local];
						}
						bay.supportM2 += a;
					}
				}
				for ( int j = first; j >= 0; ) {
					auto& bay = g.bays.open[j];
					const double a = bay.supportM2;
					bay.receiptM =
						retainRain( g, incomingM3 * a / area, Supply::Arrival, &bay, bay.impactSite ) / a;
					bay.supportM2 = 0.;
					j = bay.next;
				}
			} else if ( incomingM3 > 0. ) {
				const double accepted =
					retainRain( g, incomingM3 * wetArea / area, Supply::Arrival, nullptr, site );
				rainDepth = accepted / wetArea;
			}
			for ( int y = y0; y <= y1; ++y ) {
				const float wy = kernel( ( y - cy ) / sy );
				for ( int x = x0; x <= x1; ++x ) {
					const float w = wy * kernel( ( x - cx ) / sx );
					if ( !( w > 0 ) || !supported( *source, g, point, x, y ) )
						continue;
					Cell* c = &field_.state.cells[g.first + y * g.nx + x];
					c->target += w * volume * inv;
					if ( retained )
						continue;
					const double receipt = splitArrival ? g.bays.of( y * g.nx + x ).receiptM : rainDepth;
					commitExchange( g, *c, w * receipt, false, Supply::Arrival );
					if ( simd_all( momentum == V3{} ) )
						continue;
					const int index = g.first + y * g.nx + x;
					const int westFace = x ? index - 1 : west( g, y ),
							  southFace = y ? index - g.nx : south( g, x );
					const double share = w * openAreaM2( g, *c ) / area;
					// Project each half impulse on its wet dual face.
					// A normal component with no communicating liquid is
					// taken by a fixed wall. A partial aperture receives
					// the corresponding fraction on a smaller dual mass.
					const auto kick = [&]( bool vertical, bool plus, Grid& host, int face, float stride ) {
						const int d = vertical ? 1 : 0;
						const float dir = plus ? -.25f : .25f;
						const double candidate = share * ( .5 * momentum[d] + dir * momentum.z );
						const float aperture =
							face >= 0 ? gateAt( host, face - host.first, vertical ).open : 0.f;
						g.wallNs[d] += candidate * ( 1. - aperture );
						if ( !( aperture > 0 ) )
							return;
						g.deliveredNs[d] += candidate * aperture;
						auto& dst = field_.state.cells[face];
						float& force = vertical ? dst.kickY : dst.kickX;
						force += w * ( .5f * dv[d] + dir * dv.z ) * ( c->open * stride );
						if ( &host != &g && force != 0 )
							activate( host );
					};
					const bool right = x + 1 < g.nx || g.right >= 0, up = y + 1 < g.ny || g.top >= 0;
					auto& left = !x && westFace >= 0 ? grid_[g.left] : g;
					auto& below = !y && southFace >= 0 ? grid_[g.bottom] : g;
					const auto ratio = []( float a, float b ) { return ( 2.f * a ) / ( a + b ); };
					kick( false, true, g, right ? index : -1,
						  x + 1 == g.nx && right ? ratio( g.dx, grid_[g.right].dx ) : 1.f );
					kick( true, true, g, up ? index : -1,
						  y + 1 == g.ny && up ? ratio( g.dy, grid_[g.top].dy ) : 1.f );
					kick( false, false, left, westFace, ratio( g.dx, left.dx ) );
					kick( true, false, below, southFace, ratio( g.dy, below.dy ) );
				}
			}
		}
		if ( !retained ) {
			ring( owner, p, radiusCm, momentum );
			++revision_;
		}
		return true;
	}

	// Each physical droplet has one source account and one destination,
	// even at an open mouth. Pressure and transport still cross the seam.
	Grid* reach( uint64_t id ) {
		const auto end = grid_.begin() + size_;
		auto it = std::lower_bound( grid_.begin(), end, id,
									[]( const Grid& g, uint64_t id ) { return g.box.id < id; } );
		return it != end && it->box.id == id ? &*it : nullptr;
	}
	// Exactly one eligible reservoir supplies a typed launch. A geometric
	// wall point need not lie in an open fluid cell. The upstream support
	// is identified by reach, local cell index and a checked wet anchor.
	static int cellAt( const Grid& g, V3 p ) {
		if ( simd_any( p.xy < g.box.lowCm.xy ) || simd_any( p.xy > g.box.highCm.xy ) )
			return -1;
		const int i = std::clamp( int( g.x( p.x ) + .5f ), 0, g.nx - 1 );
		const int j = std::clamp( int( g.y( p.y ) + .5f ), 0, g.ny - 1 );
		return j * g.nx + i;
	}
	static bool anchored( const Grid& g, const water::WallAnchor& anchor ) {
		const int site = anchor.site;
		if ( site < 0 || site >= g.count() || cellAt( g, anchor.supportCm ) != site )
			return false;
		const int i = site % g.nx, j = site / g.nx;
		const auto& b = g.box;
		const V2 local = g.aperture ? g.aperture->cells[site].anchorCm
									: V2{ 100.f * g.dx * ( i + .5f ), 100.f * g.dy * ( j + .5f ) };
		const V2 canonical = V2( b.lowCm.xy ) + local;
		const V2 scale = simd_max( simd_abs( canonical ), simd_abs( V2( b.lowCm.xy ) ) + local );
		const V2 eps = 4.f * std::numeric_limits<float>::epsilon() * ( scale + 1.f );
		return simd_all( simd_abs( V2( anchor.supportCm.xy ) - canonical ) <= eps ) &&
			   supported( g, g, anchor.supportCm, i, j );
	}
	Stencil singleSite( Grid& from, Grid& g, V3 point, int site ) {
		if ( site < 0 || site >= g.count() )
			return {};
		const int i = site % g.nx, j = site / g.nx;
		if ( insideWall( from, point ) || !supported( from, g, point, i, j ) )
			return {};
		const double area = openAreaM2( g, field_.state.cells[g.first + site] );
		if ( !( area > 0. ) )
			return {};
		Stencil s{};
		s.count = 1;
		s.area = area;
		s.pieces[0] = { &g, float( i ), float( j ), 1.f, 1.f, area, i, i, j, j, &from, site, point };
		return s;
	}
	Stencil spraySite( Grid& g, V3 point, int site ) {
		if ( cellAt( g, point ) != site )
			return {};
		return singleSite( g, g, point, site );
	}
	// The containing cell can put its anchor behind a wall. In this rare
	// case take the largest visible interpolation coefficient, retaining
	// one source or receiving inventory even across a linked hydraulic seam.
	Stencil visibleSupport( Grid*& g, V3 point, int& site ) {
		Grid& origin = *g;
		float best = 0;
		const auto see = [&]( const Grid& tile, int x, int y, float weight ) {
			const int j = y * tile.nx + x;
			if ( weight > best ||
				 ( weight == best && ( tile.box.id < g->box.id || ( &tile == g && j < site ) ) ) ) {
				best = weight;
				g = &grid_[&tile - grid_.data()];
				site = j;
			}
		};
		const auto value = query( origin, point, see );
		if ( !value.valid || !( best > 0 ) )
			return {};
		return singleSite( origin, *g, point, site );
	}
	static bool sphereClear( const Grid& g, V3 p, float r ) {
		if ( !g.bank )
			return true;
		const auto low = g.box.lowCm, high = g.box.highCm;
		const V3 local = p - V3{ low.x, low.y, high.z };
		const V2 pitch = V2( high.xy - low.xy ) / V2{ float( g.nx ), float( g.ny ) };
		return !water::wall::touches( *g.bank, local, r, g.nx, g.ny, pitch );
	}
	struct SourceDraw {
		water::Response response{};
		water::Parcel parcel{};
		liquids::Charge offered{};
		double density{}, maximumKg{};
		Lineage history{};
		int site = -1;
		water::Condensed contents( double kg ) const {
			if ( !offered.massKg )
				return water::Condensed::launch( parcel, kg );
			const auto q = offered.portion( kg / offered.massKg );
			return { { kg, q.saltKg, q.enthalpyJ }, 0., density };
		}
	};
	static bool localLiquid( const liquids::Portion& grant, water::Parcel& sample, water::Response& law ) {
		if ( !grant || !std::isfinite( grant.densityKgM3 + grant.pressurePa + grant.charge.massKg ) ||
			 grant.pressurePa < 1000. || grant.pressurePa > 1.e7 ||
			 ::engine::physics::thermo::catalog::find( grant.profile->uuid ) != grant.profile )
			return false;
		const auto state = liquids::advance( *grant.profile, grant.pressurePa, grant.charge );
		if ( state.phase.iceKg > 0. || state.vaporKg || state.rejectedJ || !( state.phase.liquidKg > 0. ) )
			return false;
		const auto p = liquids::atPhase( *grant.profile, grant.pressurePa, state.phase );
		law.viscosityPaS = float( p.viscosityPaS );
		law.tensionNm = float( p.tensionNm );
		sample = { sample.source, grant.profile->uuid,		  p.kelvin,
				   p.pressurePa,  float( grant.densityKgM3 ), law.tensionNm };
		return sample.valid() && water::validResponse( law );
	}
	// Explicit wet sides name their only eligible reservoir. An
	// unanchored driver samples the exposed support of its geometric hit
	// exactly as a landing does, including a linked receiving tile.
	template <class Read>
	SourceDraw draw( Grid& origin, V3 point, int site, const Read& read, bool driver = false ) {
		if ( site >= 0 && cellAt( origin, point ) != site )
			return {};
		Grid* donor = &origin;
		if ( driver && origin.bank ) {
			const int cell = cellAt( origin, point );
			if ( cell < 0 )
				return {};
			if ( !supported( origin, origin, point, cell % origin.nx, cell / origin.nx ) ) {
				const auto st = visibleSupport( donor, point, site );
				if ( !( st.area > 0. ) )
					return {};
			}
		}
		Grid& g = *donor;

		SourceDraw result{};
		result.site = site;
		result.response = response( g );
		result.parcel.source = g.box.id;
		constexpr bool tracked = requires { read.reserveProvenance( g.box.id, site, 0. ); };
		if constexpr ( tracked ) {
			if ( !g.liquidState.profile )
				return {};
		}
		if constexpr ( !std::is_same_v<Read, std::nullptr_t> ) {
			if ( g.liquidState.profile ) {
				if ( result.site < 0 )
					result.site = cellAt( g, point );
				const auto st = singleSite( origin, g, point, result.site );
				if ( !( st.area > 0. ) )
					return {};
				const auto maximum = available( st );
				if ( !( maximum > 0. ) )
					return {};
				const liquids::Portion portion = read( g.box.id, result.site, maximum );
				if ( !localLiquid( portion, result.parcel, result.response ) )
					return {};
				if constexpr ( tracked ) {
					// Both read-only grants describe this same support and
					// available volume. Never blend a stale or unrelated
					// history into the emitted charge.
					const auto source = read.reserveProvenance( g.box.id, result.site, maximum );
					const auto& q = source.quantity;
					if ( q.massKg != portion.charge.massKg || q.saltKg != portion.charge.saltKg ||
						 q.enthalpyJ != portion.charge.enthalpyJ ||
						 !( source.birthKgS >= 0. && source.originalKg >= 0. &&
							source.originalKg <= q.massKg ) )
						return {};
					result.history = { source.birthKgS / q.massKg, source.originalKg / q.massKg };
					if ( !std::isfinite( result.history.birthS ) )
						return {};
				}
				result.offered = portion.charge;
				result.density = portion.densityKgM3;
				result.maximumKg = std::min( portion.charge.massKg, maximum * result.density );
				return result;
			}
		}
		const auto& p = g.liquidState.surface;
		result.parcel = { g.box.id,		g.box.condition.material, p.kelvin,
						  p.pressurePa, g.box.densityKgM3,		  result.response.tensionNm };
		result.density = g.box.densityKgM3;
		result.maximumKg = std::numeric_limits<double>::infinity();
		return result;
	}
	Stencil localStencil( Grid& owner, V3 p, float radiusCm ) {
		Stencil s = footprint( owner, p, radiusCm );
		if ( !s.count || s.pieces[0].grid != &owner )
			return {};
		s.count = 1;
		s.area = s.pieces[0].wetArea;
		return s;
	}
	// Hold the pressure impulse until the admissions are known. The
	// actual displaced volume is committed by the contact callback.
	void pressure( uint64_t id, V3 start, V3 end, float verticalCm, float rimCm, Grid& owner, V3 pointCm,
				   float radiusCm, V3 slip, V3& reaction, float impulseNs, float down, float inverseKg,
				   float entrainedKg ) {
		auto& q = field_.state.drops;
		if ( !( impulseNs > 0 && down > 0 && slip.z < 0 && start.z > end.z && entrainedKg > 0 ) ||
			 q.strikes >= Transfer::maxStrikes || response().sprayWorkFraction == 0 ||
			 response().sprayMassFraction == 0 )
			return;
		const auto impact = entry( start, end, verticalCm );
		if ( !impact.reach || start.z - verticalCm < impact.pointCm.z )
			return;
		Grid* source = reach( impact.reach );
		const float depth = .01f * ( impact.pointCm.z - source->box.lowCm.z );
		// A typed column can hold mobile liquid different from its fill.
		// Only a prescribed response is an admissible pre-solve bound.
		if ( !( depth > 0 ) )
			return;
		if ( !source->liquidState.profile &&
			 !water::sheet( radiusCm, depth, -slip.z, 0, impact.densityKgM3, response( *source ) ).count )
			return;
		const float work = impulseNs * ( down - .5f * impulseNs * inverseKg );
		if ( !( work > 0 && std::isfinite( work ) ) )
			return;
		q.pending[q.strikes++] = {
			id,		  impact.reach, owner.box.id,	 impact.pointCm, pointCm, impact.currentMps, slip, reaction,
			radiusCm, rimCm,		impact.fraction, impulseNs,		 work,	  entrainedKg };
		reaction = {};
	}
	// Resolving one strike is serial and bounded. The physical carrier
	// velocity is already present. Charge its change, new surface area,
	// lift above water and horizontal recoil against the entry work.
	template <class Admit>
	unsigned eject( const Strike& h, V3 gravity, Admit& admit, unsigned& offers, unsigned& trials, V3& reaction,
					const SourceDraw& source, const water::wall::Jet* jet = nullptr,
					water::WallReceipt* wall = nullptr ) {
		auto& q = field_.state.drops;
		if ( offers >= Transfer::offersPerInterval || trials >= Transfer::trialsPerInterval || !q.space() )
			return 0;
		Grid& g = *reach( h.reach );
		if ( !source.density )
			return 0;
		const auto& d = source.response;
		const auto& parcel = source.parcel;
		const float rho = parcel.densityKgM3;
		const auto sheet = jet ? jet->spray
							   : water::entrySheet( h.radiusCm, .01f * ( h.surfaceCm.z - g.box.lowCm.z ),
													-h.slipMps.z, std::max( 0.f, -gravity.z ), rho, d );
		if ( !sheet.count )
			return 0;
		Grid& donor = parcel.source == h.reach ? g : *reach( parcel.source );
		const V3 contact = jet && jet->impact.anchor.site >= 0 ? jet->impact.anchor.supportCm : h.surfaceCm;
		const auto st = source.site < 0 ? localStencil( g, contact, h.radiusCm )
										: singleSite( g, donor, contact, source.site );
		const double wetLimit =
			( storageM2( donor ) * donor.depth * ( 1. - 4.e-6 ) - q.removedM3( parcel.source ) ) *
			source.density;
		const double limit = std::min( { ( jet ? jet->massKg : double( h.entrainedKg ) ) * d.sprayMassFraction,
										 wetLimit, source.maximumKg } );
		if ( !( limit > 0 ) )
			return 0;
		const double budget = ( jet ? jet->workJ : double( h.workJ ) ) * d.sprayWorkFraction;
		const uint64_t base = ( h.id * 0x9e3779b97f4a7c15ULL ) ^ std::rotl( h.reach, 31 ) ^
							  ( ( q.sequence + 1 ) * 1099511628211ULL );
		std::minstd_rand rng( uint32_t( base ^ ( base >> 32 ) ) );
		const auto unit = [&]() { return float( rng() ) * ( 1.f / 2147483648.f ); };
		const float turn = 2.f * std::numbers::pi_v<float>, phase = turn * unit();
		const V2 drift = d.sprayTangentRatio * h.slipMps.xy / simd_length( h.slipMps );
		double kg = 0, spent = 0, totalKick = 0;
		unsigned admitted = 0;
		V2 recoil{};
		for ( unsigned j = 0; j < sheet.count && offers < Transfer::offersPerInterval &&
							  trials < Transfer::trialsPerInterval && q.space();
			  ++j ) {
			++trials;
			water::Contact c{};
			c.reach = parcel.source;
			c.densityKgM3 = rho;
			c.availableM3 = available( st );
			const double wetKg = c.availableM3 * source.density;
			float wanted;
			if ( jet ) {
				const auto u = unit(), v = unit();
				wanted = sheet.meanRadiusCm * water::wall::Jet::relativeSize( u, v );
			} else {
				// Five unit exponentials produce a unit-mean shape-5 gamma
				// variate after division by five (Villermaux and Bossa §5).
				double sample = 1;
				for ( int trial = 0; trial < 5; ++trial )
					sample *= unit();
				wanted = sheet.meanRadiusCm * float( -.2 * std::log( sample ) );
			}
			const float r = water::dropRadiusCm( wanted, std::min( limit - kg, wetKg ), rho, d );
			if ( !( r > 0 ) )
				break;
			const double m = water::dropKg( r, rho );
			if ( m + kg > limit || !( wetKg > m ) )
				continue;
			const float theta = phase + turn * ( j + .5f * ( unit() - .5f ) ) / sheet.count;
			const V2 radial{ std::cos( theta ), std::sin( theta ) };
			const float vertical = std::lerp( d.sprayMinVertical, 1.f, unit() );
			V3 p = h.surfaceCm, v{}, siteMps = h.flowMps, origin = h.surfaceCm;
			if ( jet ) {
				// Jet birth is attached to the authored face, not a circle
				// around the carrier. Never launch through the opposite bank.
				if ( 50.f * jet->impact.widthM < r )
					continue;
				// A fixed 10 μm separation is resolved in contact coordinates.
				// A centre without representable clearance is declined below.
				constexpr float eps = .001f;
				const float across = 2.f * ( ( j + unit() ) / sheet.count ) - 1.f;
				p = jet->launchSite( r, across, eps );
				bool clear = false;
				for ( unsigned pass = 0; pass < 2; ++pass ) {
					// Project the inclined skin along its up-tangent for the
					// static hydraulic test. At the actual height test the sphere
					// against the original wet faces, including adjacent corners.
					const V3 foot = jet->impact.anchor.site < 0
										? p
										: p - jet->up * ( ( p.z - g.box.highCm.z ) / jet->up.z );
					const int target = column( foot, r );
					if ( target < 0 || !( bit( target ) & ( bit( g ) | g.neighbours ) ) )
						break;
					const Grid& landing = grid_[target];
					const auto local = query( landing, foot );
					if ( !local.valid || local.surfaceCm <= landing.box.lowCm.z ||
						 !clearPath( g, landing, contact, foot ) )
						break;
					if ( p.z > local.surfaceCm + r ) {
						clear = sphereClear( g, p, r ) && ( &landing == &g || sphereClear( landing, p, r ) );
						break;
					}
					p += jet->up * ( ( local.surfaceCm + r + eps - p.z ) / jet->up.z );
				}
				if ( !clear || !( water::wall::norm2( p ) < 1.e14 ) ||
					 simd_dot( p - h.surfaceCm, jet->impact.normal ) < r )
					continue;
				origin = jet->crestCm;
				siteMps = jet->pointVelocity( p );
				if ( !( simd_dot( siteMps - jet->impact.incidentMps, jet->impact.normal ) > 0 ) )
					continue;
				v = jet->velocity( p, vertical, theta, d );
				if ( !( simd_dot( v - siteMps, jet->impact.normal ) > 0 ) )
					continue;
			} else {
				const V2 lateral = radial * std::sqrt( 1.f - vertical * vertical ) + drift;
				const V3 rel = sheet.speedMps * simd_normalize( V3{ lateral.x, lateral.y, vertical } );
				v = h.flowMps + rel;
				p.xy += radial * ( h.rimCm + r );
				const int target = column( p, r );
				if ( target < 0 || !( bit( target ) & ( bit( g ) | g.neighbours ) ) )
					continue;
				const auto local = query( grid_[target], p );
				if ( !local.valid || local.surfaceCm <= grid_[target].box.lowCm.z ||
					 !clearPath( g, grid_[target], h.surfaceCm, p ) )
					continue;
				p.z = std::nextafter( local.surfaceCm + r, std::numeric_limits<float>::infinity() );
				// A clear path for the centre does not guarantee clearance for the sphere.
				if ( !sphereClear( g, p, r ) ||
					 ( &g != &grid_[target] && !sphereClear( grid_[target], p, r ) ) )
					continue;
			}
			if ( !( v.z > 0 && within( v, 1.e4f ) ) )
				continue;
			const V3 launch = v - siteMps;
			const V2 kick = float( m ) * launch.xy;
			const double kinetic =
				.5 * m * ( jet ? water::wall::norm2( launch ) : simd_length_squared( launch ) );
			const double lift = m * std::max( 0.f, -.01f * simd_dot( gravity, p - origin ) );
			const double skin = 4. * std::numbers::pi * .0001 * r * r * d.tensionNm;
			// Charge an upper bound on finite-wall recoil across different
			// lever arms. The prescribed carrier limit has inverseKg == 0.
			const double kickNs = jet ? m * std::sqrt( water::wall::norm2( jet->impact.incidentMps - v ) ) : 0.;
			const double recoilJ =
				jet ? .5 * jet->impact.inverseKg * kickNs * ( kickNs + 2. * totalKick )
					: .5 * ( simd_length_squared( kick ) + 2. * std::abs( simd_dot( kick, recoil ) ) ) /
						  ( wetKg - m );
			const double cost = kinetic + lift + skin + recoilJ;
			// Loss stays with the original impact. Only the exported work
			// changes the pressure reaction or the admission receipt.
			const double lossJ = ( kg + m ) * sheet.viscousJkg;
			if ( !( cost > 0 && spent + cost + lossJ <= budget ) )
				continue;
			const water::Cargo ticket = q.offer( m );
			const water::Splash drop{
				ticket,	 parcel.source, base ^ ( uint64_t( j + 1 ) * 0xbf58476d1ce4e5b9ULL ), p, v, r,
				h.start, parcel };
			++offers;
			const auto receipt = admit( drop );
			if ( receipt == water::Admission::Denied )
				continue;
			if ( receipt != water::Admission::Accepted )
				throw std::logic_error( "Unknown spray decision" );
			reserve( st, c, m, true, source.density );
			q.update( parcel.source, m / source.density );
			q.commit( ticket, r, cost, parcel, source.contents( m ), source.history );
			activate( donor );
			if ( jet ) {
				const V3 pulse = float( m ) * ( jet->impact.incidentMps - v );
				totalKick += kickNs;
				wall->particleNs += float( m ) * v;
				wall->wallNs += pulse;
				wall->wallNms += simd_cross( ( p - h.surfaceCm ) * .01f, pulse );
				wall->wallWorkJ += double( simd_dot( pulse, siteMps ) );
			} else
				recoil += kick;
			kg += m;
			spent += cost;
			++admitted;
		}
		if ( jet ) {
			wall->drops = admitted;
			wall->kg = kg;
			wall->spentJ = spent;
		} else {
			reaction.xy -= recoil;
			reaction.z += h.entryNs * float( spent / h.workJ );
		}
		return admitted;
	}
	// No consumer means the complete pressure impulse returns to the
	// ordinary owner. There is no deferred replay on a later interval.
	void finishPressure( const Strike& h, V3 reaction ) {
		deposit( *reach( h.owner ), h.centreCm, h.radiusCm, 0, reaction );
	}
	void refundPending() {
		auto& q = field_.state.drops;
		for ( unsigned i = 0; i < q.strikes; ++i )
			finishPressure( q.pending[i], q.pending[i].reactionNs );
		q.strikes = 0;
		q.walls.count = 0;
	}

	// The exchange ledger precedes pressure. A dry parcel has no pressure,
	// no body support and no tangential stress. Deposits, withdrawal and a
	// uniform rain offset affect depth exactly once. A face's pending delta
	// belongs to the next state, never to a neighbour's donor budget.
	static double mobileM( const Grid& g, const Cell& c ) {
		if ( c.open <= 0.f )
			return 0;
		return std::max( 0., double( g.depth ) + c.rise + c.exchange + g.uniformM );
	}
	static double pressureDepthM( const Grid& g, const Cell& c ) {
		const double h = mobileM( g, c );
		return h > 0 ? h + ( g.active ? c.target : c.solid ) : 0.;
	}
	struct ColumnLaw {
		float nu, loss;
		V2 stress;
	};
	ColumnLaw columnLaw( const Grid& g ) const {
		const auto& law = response( g );
		return { law.viscosityPaS / g.box.densityKgM3, law.bulkDecayPerS, shearPerDensity( g ) };
	}
	// Dual control volume, bounded by each half-cell. A seam can join
	// rectangles with different pitches. Weight stress by the receiving
	// width, viscosity by the participating liquid cross section.
	template <bool interior>
	static void face( const Grid& aGrid, const Grid& bGrid, Cell& a, Cell& b, float& v,
					  water::ViscousColumn& modes, float& receipt, float da, float db, float gravity,
					  float lateral, float current, ColumnLaw left, ColumnLaw right, float stressA,
					  float stressB, float aperture = 1.f, int ia = -1, int ib = -1 ) {
		const float kick = receipt;
		receipt = 0;
		if ( aperture <= 0 || a.open <= 0 || b.open <= 0 ) {
			v = 0;
			modes = {};
			return;
		}
		const double A = mobileM( aGrid, a ), B = mobileM( bGrid, b );
		const float ha = float( A ), hb = float( B );
		if ( !( ha > 0 || hb > 0 ) ) {
			v = 0;
			modes = {};
			return;
		}
		const float fraction = interior ? .5f : da / ( da + db );
		const float aShare = fraction * ha, bShare = ( 1.f - fraction ) * hb;
		const float h = aShare + bShare;
		// A square this small is subnormal in the float momentum
		// solve. Leave the double volume ledger intact for refill.
		if ( h < std::sqrt( std::numeric_limits<float>::min() ) ) {
			v = 0;
			modes = {};
			return;
		}
		const float inv = 1.f / h;
		float nu = interior ? left.nu : ( aShare * left.nu + bShare * right.nu ) * inv;
		double densityHead = 0.;
		if ( a.local.rho || b.local.rho ) {
			const double ra = rho( aGrid, a ), rb = rho( bGrid, b );
			if ( a.local.rho ) {
				left.nu = float( a.local.viscosity / ra );
				stressA *= float( aGrid.box.densityKgM3 / ra );
			}
			if ( b.local.rho ) {
				right.nu = float( b.local.viscosity / rb );
				stressB *= float( bGrid.box.densityKgM3 / rb );
			}
			nu = left.nu == right.nu ? left.nu : ( aShare * left.nu + bShare * right.nu ) * inv;
			// Depth-integrated pressure is g rho h²/2. Dividing
			// its signed jump by the mean mass per plan area gives
			// the hydrostatic head difference plus the term below.
			// The product form preserves small head differences and
			// does not propel water out of an empty cell.
			if ( ra != rb && A > 0. && B > 0. )
				densityHead = ( ra - rb ) * A * B / ( ra * A + rb * B );
		}
		const float loss = interior ? left.loss : ( aShare * left.loss + bShare * right.loss ) * inv;
		// Debit comoving liquid at its own velocity. Passive supply has no
		// momentum. A return already carrying relative velocity is charged
		// through its kick once and carries the comoving part separately.
		const float addA = a.supplyM;
		const float addB = b.supplyM;
		const float retained = std::max( 0.f, 1.f - ( fraction * addA + ( 1.f - fraction ) * addB ) * inv );
		const float stride = .5f * ( da + db );
		float pitch = std::min( da, db );
		if ( a.open < aperture || b.open < aperture )
			pitch = std::min( pitch, std::min( da * a.open, db * b.open ) / aperture );
		const float speedLimit = .22f * pitch / SimulationTick;
		const float stableGravity = std::min( gravity, 3.f * speedLimit * speedLimit / std::max( ha, hb ) );
		// Differences precede the float cast to preserve millimetre setup
		// even with a deep rest column. Displacement increases head only.
		const float pressure = float( pressureDepthM( aGrid, a ) - pressureDepthM( bGrid, b ) + densityHead );
		const float Aload = ha > 0 ? stressA : 0.f, Bload = hb > 0 ? stressB : 0.f;
		const float shear = inv * ( ( a.open == 1.f && b.open == 1.f )
										? loadAtFace( a, b, Aload, Bload, da, db )
										: fraction * Aload * exposedFraction( aGrid, a, ia ) +
											  ( 1.f - fraction ) * Bload * exposedFraction( bGrid, b, ib ) );
		modes.update( v, ( kick * aGrid.depth ) * inv, retained, lateral + stableGravity * pressure / stride,
					  shear, nu * inv * inv, loss, SimulationTick, speedLimit );

		if ( ( ha <= 0 && v > 0 ) || ( hb <= 0 && v < 0 ) ) {
			// No momentum or unresolved shear can leave a dry donor.
			v = 0;
			modes = {};
		}

		// Advect perturbations against a maintained rest stream. Subtract
		// only the mutually wet part of the datum, so the stream can never
		// draw liquid backwards out of a dry upstream cell.
		const float rest = std::min( aGrid.depth, std::min( ha, hb ) );
		const float imposed = std::clamp( current, -speedLimit, speedLimit );
		const float flow = v * ( v >= 0 ? ha : hb ) + imposed * ( ( imposed >= 0 ? ha : hb ) - rest );
		// Each face receives at most 24% of its actual donor. Four
		// simultaneous outflows cannot empty a positive depth. The same
		// signed area crosses both charts, even with unequal pitches.
		receipt =
			std::clamp( SimulationTick * flow * aperture, -.24f * db * hb * b.open, .24f * da * ha * a.open );
		a.delta -= double( receipt ) / ( double( da ) * a.open );
		b.delta += double( receipt ) / ( double( db ) * b.open );
	}
	template <bool interior> uint64_t advance( Grid& g, V3 gravity ) {
		uint64_t touched = 0;
		const float down = std::max( 0.f, -gravity.z );
		const ColumnLaw law = columnLaw( g );
		const Grid& east = interior || g.right < 0 ? g : grid_[g.right];
		const Grid& north = interior || g.top < 0 ? g : grid_[g.top];
		const ColumnLaw xLaw = interior ? law : columnLaw( east );
		const ColumnLaw yLaw = interior ? law : columnLaw( north );
		const auto* const base = field_.state.cells.data();
		const auto xFlux = [&]( Cell& a, Cell& b ) {
			const int ia = int( &a - base ) - g.first, ib = int( &b - base ) - east.first;
			face<interior>( g, east, a, b, a.vx, a.crossX, a.kickX, g.dx, east.dx, down, gravity.x,
							.5f * ( g.box.currentMps.x + east.box.currentMps.x ), law, xLaw, law.stress.x,
							xLaw.stress.x, gateAt( g, ia, false ).open, ia, ib );
		};
		const auto yFlux = [&]( Cell& a, Cell& b ) {
			const int ia = int( &a - base ) - g.first, ib = int( &b - base ) - north.first;
			face<interior>( g, north, a, b, a.vy, a.crossY, a.kickY, g.dy, north.dy, down, gravity.y,
							.5f * ( g.box.currentMps.y + north.box.currentMps.y ), law, yLaw, law.stress.y,
							yLaw.stress.y, gateAt( g, ia, true ).open, ia, ib );
		};

		if constexpr ( interior ) {
			for ( int y = 0; y < g.ny; ++y ) {
				Cell* row = &field_.state.cells[g.first + y * g.nx];
				for ( int x = 0; x < g.nx - 1; ++x )
					xFlux( row[x], row[x + 1] );
				if ( y == g.ny - 1 )
					continue;
				for ( int x = 0; x < g.nx; ++x )
					yFlux( row[x], row[x + g.nx] );
			}
			return 0;
		}
		if ( g.right >= 0 && ( g.active || grid_[g.right].active ) ) {
			Grid& n = grid_[g.right];
			for ( int y = 0; y < g.ny; ++y ) {
				Cell& a = field_.state.cells[g.first + ( y + 1 ) * g.nx - 1];
				Cell& b = field_.state.cells[n.first + y * n.nx];
				xFlux( a, b );
				// A previously idle receiver can gain less than the
				// local head tolerance before its first interior solve.
				// The shared face velocity lives on its lower neighbour.
				if ( a.kickX > 0.f && !n.active )
					n.dynamic = true;
				if ( a.kickX < 0.f && !g.active )
					g.dynamic = true;
				if ( a.kickX != 0 || a.vx != 0 || b.delta != 0 || simd_any( a.crossX.fast != V2{} ) )
					touched |= bit( g ) | bit( n );
			}
		}
		if ( g.top >= 0 && ( g.active || grid_[g.top].active ) ) {
			Grid& n = grid_[g.top];
			for ( int x = 0; x < g.nx; ++x ) {
				Cell& a = field_.state.cells[g.first + ( g.ny - 1 ) * g.nx + x];
				Cell& b = field_.state.cells[n.first + x];
				yFlux( a, b );
				// A previously idle receiver can gain less than the
				// local head tolerance before its first interior solve.
				// The shared face velocity lives on its lower neighbour.
				if ( a.kickY > 0.f && !n.active )
					n.dynamic = true;
				if ( a.kickY < 0.f && !g.active )
					g.dynamic = true;
				if ( a.kickY != 0 || a.vy != 0 || b.delta != 0 || simd_any( a.crossY.fast != V2{} ) )
					touched |= bit( g ) | bit( n );
			}
		}
		return touched;
	}

	Changed finish( Grid& g ) {
		float low = std::numeric_limits<float>::max(), high = -low, maxSpeed = 0, foam = 0;
		const float invDepth = 1.f / std::max( g.depth, response().foamDepthM );
		const float foamThreshold = SimulationTick * response().foamThresholdPerS;
		const float foamGain = response().foamGain;
		const float foamRetention = field_.state.foamRetention;
		const int end = g.first + g.count();
		g.wakeOffset = 0;
		for ( auto& bay : g.bays.open )
			bay.held = {};
		bool changed = false;
		bool wet = false;
		rigid::Bounds region{};
		g.wetSites = 0;
		water::Stored settled{};
		for ( int i = g.first; i < end; ++i ) {
			Cell& c = field_.state.cells[i];
			if ( c.open <= 0 ) {
				c.kickX = c.kickY = c.target = c.followingM = c.supplyM = c.removedM = 0;
				c.delta = 0;
				continue;
			}
			// Add incoming mass once, but excite foam only with moving
			// liquid. A level, motionless top-up cannot entrain air.
			// Near the bed carry the remainder about the bed, rather
			// than subtracting two nearly equal columns on every step.
			// Elsewhere resolve small surface changes about rest.
			const double prior = double( c.rise ) + c.exchange;
			const bool lowered = prior < -.5 * double( g.depth );
			const double exact = prior + c.delta;
			const double liquid =
				lowered ? ( double( g.depth ) + c.rise ) + c.exchange + c.delta : double( g.depth ) + exact;
			c.rise = float( lowered ? liquid - g.depth : exact );
			c.exchange = lowered ? liquid - ( double( g.depth ) + c.rise ) : exact - c.rise;
			const bool mobile = liquid + g.uniformM > 0.;
			const bool wetEdge = c.hadLiquid != mobile;
			c.hadLiquid = mobile;
			if ( !mobile )
				c.local = {};
			wet |= mobile;
			g.wetSites += mobile;
			c.supplyM = c.removedM = c.followingM = 0;
			const float churn = std::abs( c.delta ) * invDepth;
			c.foam = std::clamp( foamRetention * c.foam + foamGain * std::max( 0.f, churn - foamThreshold ),
								 0.f, 1.f );
			// A previously dormant neighbour can receive a boundary flux.
			// Its frozen exclusions persist until its own next active solve.
			if ( !mobile ) {
				c.solid = 0;
				c.foam = 0;
			} else if ( g.active )
				c.solid = c.target;
			c.kickX = c.kickY = c.target = 0;
			c.delta = 0;
			const float h = c.head();
			settled.measure( std::max( 0., liquid + g.uniformM ), exact + g.uniformM, c.solid,
							 openAreaM2( g, c ) );
			if ( g.bays.split() )
				g.bays.of( i - g.first )
					.held.measure( std::max( 0., liquid + g.uniformM ), exact + g.uniformM, c.solid,
								   openAreaM2( g, c ) );
			low = std::min( low, h );
			high = std::max( high, h );
			const float velocity = std::max( std::abs( c.vx ), std::abs( c.vy ) );
			maxSpeed = std::max( maxSpeed, velocity );
			const V2 memory = simd_max( simd_abs( c.crossX.fast ), simd_abs( c.crossY.fast ) );
			maxSpeed = std::max( maxSpeed, memory.x + memory.y );
			foam = std::max( foam, c.foam );
			// Compare to the last reported height so slow increases such as
			// accumulating rain cannot disappear between individual steps.
			const bool fast = velocity >= .06f;
			if ( wetEdge || std::abs( h - c.wakeHead ) >= .0005f || ( fast && !c.fast ) ) {
				const int x = ( i - g.first ) % g.nx, y = ( i - g.first ) / g.nx;
				const float z = g.box.highCm.z, dx = 100.f * g.dx, dy = 100.f * g.dy;
				const float x0 = g.box.lowCm.x + dx * x, y0 = g.box.lowCm.y + dy * y;
				const float bed = fast && !c.fast ? g.box.lowCm.z : z + 100.f * std::min( h, c.wakeHead );
				const rigid::Bounds a{
					{ x0 - dx, y0 - dy, bed - rigid::skinCm },
					{ x0 + 2.f * dx, y0 + 2.f * dy, z + 100.f * std::max( h, c.wakeHead ) + rigid::skinCm } };
				if ( changed )
					region.include( a );
				else
					region = a;
				changed = true;
				c.wakeHead = h;
			}
			c.fast = fast;
			g.wakeOffset = std::max( g.wakeOffset, h - c.wakeHead );
		}

		const bool anyOpen = low <= high;
		if ( !anyOpen )
			low = high = 0;
		g.peakCm = 100.f * std::max( std::abs( low ), std::abs( high ) );
		const bool phaseEdge = ( wet != g.hasLiquid );
		g.hasLiquid = wet;
		g.pool.held = settled;
		const float tolerance = std::min( 1.e-5f, g.depth * .01f );
		// Retain a static draw for depressed/dry columns. Zero-mean
		// subthreshold waves and ordinary still positive supply can retire.
		g.depressed = anyOpen && ( !wet || high < 0 || low < -tolerance );
		g.active = wet && ( ( traction_ & bit( g ) ) || g.dynamic || maxSpeed > .0001f || foam > .001f ||
							( gravity_.z < 0.f && high - low > tolerance && drivingPool( g, tolerance ) ) );
		g.dynamic = false;
		if ( !g.active )
			g.idleDigest = cellDigest( g );
		return { changed ? g.box.id : 0, region, phaseEdge };
	}

#include "Game/Physics/FluidGravity.inl"

public:
	static constexpr size_t maxCompactWords =
		1 + maxBoxes * ( 3 + 2 * maxPackets + 3 + water::windModes + ( water::windModes + 1 ) / 2 ) + capacity +
		maxNodes / 4 + 1 + water::rainHistoryWords + maxBoxes * water::rainWords +
		( capacity + 3 * maxBoxes ) / 4;
	static_assert( maxCompactWords < ( 1u << 17 ) && water::rainIntervals <= 127 );
	static constexpr size_t maxWords = maxCompactWords + 1 + maxGravityWords + 2 * maxBoxes + capacity +
									   water::WetBoundary::wordBudget + water::WetBoundary::wordBudget / 4;
	static_assert( maxWords < ( 1u << 24 ) );

	FluidWorld() : FluidWorld( water::standard ) {}
	explicit FluidWorld( const water::Profile& material ) : field_( &material ) {
		if ( !water::validResponse( material.data ) )
			resources::invalid( "Invalid water response coefficients" );
		basis_.init( material.data );
		incidentFetch_.init( material.data, maxFetchM );
		field_.state.foamRetention = std::exp( -SimulationTick / response().foamLifetimeS );
	}
	FluidWorld( water::Profile&& ) = delete;
	FluidWorld( const water::Profile&& ) = delete;
	const water::Profile& source() const { return *field_.base; }
	// A pressure/phase query is explicit. The fast path for waves,
	// particles and rigid bodies uses the cached transport state.
	// All resident liquids, including calm reaches omitted by the wave
	// encoder. Export the actual surface state, not a depth-average.
	size_t liquidSurfaces( std::span<liquids::LiquidSurface> dst, V3 offsetCm ) const {
		if ( dst.size() < size_t( size_ ) )
			throw std::length_error( "Incomplete liquid survey" );
		for ( int i = 0; i < size_; ++i ) {
			const auto& g = grid_[i];
			dst[i] = { g.box.id, g.box.lowCm + offsetCm, g.box.highCm + offsetCm, g.liquidState.profile,
					   g.liquidState.surface };
		}
		return size_t( size_ );
	}
	liquids::Properties properties( V3 pCm ) const {
		const int n = column( pCm, 0.f );
		if ( n < 0 || !grid_[n].liquidState.profile )
			throw std::invalid_argument( "No liquid material at position" );
		const Grid& g = grid_[n];
		const auto s = query( g, pCm );
		if ( !s.valid )
			throw std::invalid_argument( "Liquid site occupied by solid" );
		const auto& profile = *g.liquidState.profile;
		if ( profile.data.salinityGkg == float( s.salinityGkg ) )
			return liquids::evaluate( profile, s.temperatureK, s.pressurePa );
		auto data = profile.data;
		data.salinityGkg = float( s.salinityGkg );
		return liquids::evaluate( { profile.uuid, data }, s.temperatureK, s.pressurePa );
	}
	water::Dispersion responseAt( V3 pCm, float wavelengthM ) const {
		if ( !( wavelengthM >= 1.e-5f && wavelengthM <= 1.e5f ) )
			throw std::invalid_argument( "Liquid wavelength" );
		const int n = column( pCm, 0.f );
		if ( n < 0 )
			return {};
		const Grid& g = grid_[n];
		const auto s = query( g, pCm );
		if ( s.mobileDepthM <= 0. )
			return {};
		return water::dispersion( 2. * std::numbers::pi_v<double> / wavelengthM, float( s.mobileDepthM ),
								  std::max( 0.f, -gravity_.z ), s.densityKgM3,
								  localAt( g, pCm ).apply( g.liquidState ).response );
	}

	// Build a stable order independently of scene traversal. Keep the
	// backing ranges of retained reaches, including in-flight packets.
	bool setWater( std::span<const FluidBox> water ) {
		if ( water.size() > maxBoxes )
			return false;
		std::array<FluidBox, maxBoxes> boxes{};
		std::array<liquids::State, maxBoxes> prepared{};
		const int count = int( water.size() );
		for ( int i = 0; i < count; ++i ) {
			boxes[i] = water[i];
			if ( !valid( boxes[i] ) )
				return false;
		}
		std::sort( boxes.begin(), boxes.begin() + count,
				   []( const FluidBox& a, const FluidBox& b ) { return a.id < b.id; } );
		for ( int i = 0; i < count; ++i ) {
			auto& b = boxes[i];
			const auto* prior = reach( b.id );
			const bool retain = prior && b.condition == prior->box.condition &&
								( bool( b.condition.material ) || prior->box.densityKgM3 == b.densityKgM3 );
			if ( retain )
				prepared[i] = prior->liquidState;
			else if ( !liquids::State::resolve( b, response(), prepared[i] ) )
				return false;
			b.densityKgM3 = float( prepared[i].surface.densityKgM3 );
			if ( prior && b.condition != prior->box.condition && field_.state.drops.removedM3( b.id ) != 0 )
				return false;
			const double debit = field_.state.drops.removedM3( boxes[i].id );
			if ( debit > 0 ) {
				const V3 m = ( boxes[i].highCm - boxes[i].lowCm ) * .01f;
				if ( debit > double( m.x ) * m.y * m.z * ( 1. - 3.e-6 ) )
					return false;
			}
		}

		for ( int i = 1; i < count; ++i ) {
			if ( boxes[i].id == boxes[i - 1].id )
				return false;
			for ( int j = 0; j < i; ++j ) {
				const V3 a = simd_max( boxes[i].lowCm, boxes[j].lowCm );
				const V3 b = simd_min( boxes[i].highCm, boxes[j].highCm );
				if ( simd_all( a < b ) )
					return false;
			}
		}
		bool changed = size_ != count;
		for ( int i = 0; i < count && !changed; ++i ) {
			const FluidBox& a = grid_[i].box;
			const FluidBox& b = boxes[i];
			changed = a.id != b.id || a.condition != b.condition || simd_any( a.lowCm != b.lowCm ) ||
					  simd_any( a.highCm != b.highCm ) || a.densityKgM3 != b.densityKgM3 ||
					  simd_any( a.currentMps != b.currentMps );
		}
		if ( !changed )
			return true;
		refundPending();
		visit( rainfall_.uniform, [&]( Grid& g ) {
			expandUniform( g );
			activate( g );
		} );
		std::array<int, maxBoxes> remap;
		remap.fill( -1 );
		std::array<Grid, maxBoxes> next{};
		std::array<bool, maxBoxes + largeCount> used{};
		int old = 0;
		for ( int i = 0; i < count; ++i ) {
			const FluidBox& b = boxes[i];
			while ( old < size_ && grid_[old].box.id < b.id )
				++old;
			if ( old == size_ || !reusable( grid_[old].box, b ) ||
				 ( grid_[old].box.densityKgM3 != b.densityKgM3 && field_.state.drops.removedM3( b.id ) != 0 ) )
				continue;
			Grid& g = next[i];
			g = grid_[old];
			g.liquidState = prepared[i];
			remap[old] = i;
			if ( g.box.densityKgM3 != b.densityKgM3 || simd_any( g.box.currentMps != b.currentMps ) ) {
				wake( b );
				if ( g.idleDigest )
					g.active = true;
			}
			g.box = b;
			const int slot = g.first < maxBoxes * small ? g.first / small
														: maxBoxes + ( g.first - maxBoxes * small ) / large;
			used[slot] = true;
		}
		for ( int i = 0; i < size_; ++i )
			if ( remap[i] < 0 )
				wake( grid_[i].box );
		// An evicted contact may have shared its displacement with a
		// retained neighbour. Reschedule both halves before losing the link.
		int retained = 0;
		for ( int i = 0; i < restCount_; ++i ) {
			AtRest r = rests_[i];
			const int nextIndex = remap[r.reach];
			const Grid& g = grid_[r.reach];
			if ( nextIndex < 0 || ( g.left >= 0 && remap[g.left] < 0 ) ||
				 ( g.right >= 0 && remap[g.right] < 0 ) || ( g.bottom >= 0 && remap[g.bottom] < 0 ) ||
				 ( g.top >= 0 && remap[g.top] < 0 ) ) {
				displaced( r );
				visit( g.neighbours, [&]( Grid& n ) {
					int j = remap[&n - grid_.data()];
					if ( j >= 0 && n.active )
						next[j].active = true;
				} );
				if ( nextIndex < 0 )
					continue;
				next[nextIndex].active = true;
			}
			r.reach = nextIndex;
			rests_[retained++] = r;
		}
		restCount_ = retained;
		int pool = 0, wide = maxBoxes;
		for ( int i = 0; i < count; ++i ) {
			if ( next[i].nx )
				continue;
			const FluidBox& b = boxes[i];
			wake( b );
			const V3 span = b.highCm - b.lowCm;
			while ( wide < maxBoxes + largeCount && used[wide] )
				++wide;
			if ( std::min( float( span.x ), float( span.y ) ) > 200.f &&
				 span.x * span.y > small * 30.f * 30.f && wide < maxBoxes + largeCount ) {
				next[i] = layout( b, maxBoxes * small + ( wide++ - maxBoxes ) * large, large );
			} else {
				while ( used[pool] )
					++pool;
				next[i] = layout( b, pool++ * small, small );
			}
			// Transient waves leave with the reach. The signed mass sent
			// into spray survives, including final settlement elsewhere.
			Grid& g = next[i];
			g.liquidState = prepared[i];
			const double net = field_.state.drops.removedM3( g.box.id );
			Cell fill{};
			if ( net != 0 ) {
				const double level = -net / ( g.area() * g.count() );
				fill.rise = float( level );
				fill.exchange = level - fill.rise;
				g.peakCm = 100.f * std::abs( fill.rise );
				g.pool.held.add( level * g.area() * g.count() );
				g.active = true;
			}
			std::fill_n( field_.state.cells.data() + g.first, g.count(), fill );
			std::fill_n( field_.state.cover.data() + g.first, g.count(), water::clearSky );
			std::fill_n( field_.state.exposure.data() + next[i].nodeFirst(), next[i].nodes(), 0u );
		}
		grid_ = next;
		bankWords_ = 0;
		for ( int i = 0; i < count; ++i )
			if ( grid_[i].bank )
				bankWords_ += grid_[i].bank->packet.size();
		size_ = count;
		links();
		rebuildApertures();
		rebindPorts();
		updateExposure();
		catchment();
		rainBands();
		active_ = detail_ = depressed_ = 0;
		for ( int i = 0; i < size_; ++i ) {
			Grid& g = grid_[i];
			if ( g.active || gravity_.x != 0 || gravity_.y != 0 )
				activate( g );
			if ( g.detail )
				detail_ |= bit( i );
			if ( g.depressed )
				depressed_ |= bit( i );
		}
		++revision_;
		return true;
	}

	// Fit static cross-sections only when a district arrives. A
	// simulation snapshot shares the immutable spatial table. Motion and
	// rebase cannot detach the table from its hydraulic frame.
	void setMargins( std::span<const water::Skin> faces ) {
		if ( faces.empty() && !bankWords_ )
			return;
		for ( const auto& s : faces ) {
			const auto end = grid_.begin() + size_;
			auto entry = std::lower_bound( grid_.begin(), end, s.reach,
										   []( const Grid& x, uint64_t id ) { return x.box.id < id; } );
			if ( entry == end || entry->box.id != s.reach )
				throw std::invalid_argument( "No matching hydraulic volume" );
		}
		std::array<std::shared_ptr<const water::WetBoundary>, maxBoxes> next;
		bool changed = false;
		size_t words = 0;
		for ( int i = 0; i < size_; ++i ) {
			const auto& g = grid_[i];
			auto b = water::WetBoundary::fit( faces, g.box, g.nx, g.ny );
			if ( b ) {
				words += b->packet.size();
				if ( words > water::WetBoundary::wordBudget )
					throw std::length_error( "Waterline page budget" );
				if ( g.bank && g.bank->digest == b->digest && g.bank->packet.size() == b->packet.size() &&
					 std::equal( g.bank->packet.begin(), g.bank->packet.end(), b->packet.begin(),
								 []( V4 a, V4 r ) { return simd_all( a == r ); } ) )
					b = g.bank;
			}
			changed |= b != g.bank;
			next[i] = std::move( b );
		}
		if ( !changed )
			return;
		for ( int i = 0; i < size_; ++i )
			grid_[i].bank = std::move( next[i] );
		bankWords_ = words;
		rebuildApertures();
		rebindPorts();
		updateExposure();
		catchment();
		++revision_;
	}
	void shift( V3 deltaCm ) {
		if ( !within( deltaCm, 1.e7f ) || simd_all( deltaCm == V3{} ) )
			return;
		for ( int i = 0; i < size_; ++i ) {
			grid_[i].box.lowCm += deltaCm;
			grid_[i].box.highCm += deltaCm;
		}
		auto& q = field_.state.drops;
		for ( unsigned i = 0; i < q.strikes; ++i ) {
			q.pending[i].surfaceCm += deltaCm;
			q.pending[i].centreCm += deltaCm;
		}
		q.walls.shift( deltaCm );
		for ( unsigned i = 0; i < q.heldCount; ++i )
			q.held[i].pointCm += deltaCm;
		originXcm_ -= deltaCm.x;
		originYcm_ -= deltaCm.y;
		for ( int i = 0; i < lastCount_; ++i )
			previous_[i].p += deltaCm;
		for ( int i = 0; i < thisCount_; ++i )
			current_[i].p += deltaCm;
		for ( int i = 0; i < restCount_; ++i )
			rests_[i].p += deltaCm;
		for ( int i = 0; i < changeCount_; ++i ) {
			changes_[i].area.low += deltaCm;
			changes_[i].area.high += deltaCm;
		}
		++revision_;
	}

	template <class Cover> void setShelter( const Cover& cover ) {
		bool changed = false, rainfallChanged = false;
		for ( int i = 0; i < size_; ++i ) {
			const Grid& g = grid_[i];
			for ( int y = 0; y < g.ny; ++y )
				for ( int x = 0; x < g.nx; ++x ) {
					auto& prior = field_.state.cover[g.first + y * g.nx + x];
					const uint16_t mask = visibility( g, x, y, [&]( V3 p ) { return !cover.blocked( p ); } );
					if ( uint16_t( prior ) != mask ) {
						prior = ( prior & ~uint64_t( water::clearSky ) ) | mask;
						rainfallChanged = true;
					}
				}
			if ( basis_.k[0] * g.depth < 1.f )
				continue;
			for ( int y = 0; y <= g.ny; ++y )
				for ( int x = 0; x <= g.nx; ++x ) {
					const float px = x == g.nx ? g.box.highCm.x : g.box.lowCm.x + x * ( 100.f * g.dx );
					const float py = y == g.ny ? g.box.highCm.y : g.box.lowCm.y + y * ( 100.f * g.dy );
					uint32_t& m = field_.state.exposure[g.node( x, y )];
					const bool blocked = cover.blocked( V3{ px, py, g.box.highCm.z } );
					if ( blocked == bool( m & blockedNode ) )
						continue;
					changed = true;
					m = blocked ? blockedNode : 0;
				}
		}
		if ( rainfallChanged ) {
			const uint64_t before = rainfall_.visible;
			catchment();
			if ( before || rainfall_.visible )
				++revision_;
		}
		if ( changed ) {
			const uint64_t before = swell_;
			updateExposure();
			if ( before || swell_ )
				++revision_;
		}
	}
	// Once enabled the receiving field is authoritative even at zero
	// rate. A visible atmospheric tracer can still deliver its impulse.
	void setRain( float liquidKgM2s ) {
		if ( !( liquidKgM2s >= 0 && std::isfinite( liquidKgM2s ) ) )
			throw std::invalid_argument( "Invalid incident liquid flux" );
		if ( rainfall_.owns && rainfall_.requested == liquidKgM2s )
			return;
		if ( !rainfall_.owns ) {
			rainfall_.owns = true;
			rainBands();
		}
		rainfall_.requested = liquidKgM2s;
		rainfall_.project( gravity_ );
	}
	bool ownsRain() const { return rainfall_.owns; }
	water::RainSample rainSample( V3 p ) const {
		if ( !within( p, 1.e7f ) )
			return {};
		const int index = column( p );
		if ( index < 0 )
			return {};
		const Grid& g = grid_[index];
		const int u = std::clamp( int( ( g.x( p.x ) + .5f ) * 4 ), 0, 4 * g.nx - 1 );
		const int v = std::clamp( int( ( g.y( p.y ) + .5f ) * 4 ), 0, 4 * g.ny - 1 );
		const uint16_t mask = field_.state.cells[g.first + ( v / 4 ) * g.nx + u / 4].sky;
		if ( !( mask & ( 1u << ( ( v % 4 ) * 4 + u % 4 ) ) ) )
			return {};
		return { 1.f, rainfall_.incident, g.rain.variance, g.rain.selected(),
				 g.rain.variance * g.rain.band.varianceDenominator };
	}

	// A kinematic spectrum can be prescribed without supplying any
	// air mass. The live world specifies the actual atmospheric density.
	void setWind( V3 exteriorMps, float airKgM3 = 0.f ) {
		if ( !within( exteriorMps, 200.f ) || !( airKgM3 >= 0.f && airKgM3 <= 10.f ) ||
			 ( airKgM3_ == airKgM3 && simd_all( air_ == exteriorMps.xy ) ) )
			return;
		airKgM3_ = airKgM3;
		air_ = exteriorMps.xy;
		updateForcing();
	}

	// At reset only, after the domain and shelter are installed.
	// Existing waves retain their phase on repeated requests. Normal
	// forcing changes should use setWind, including a new gust.
	void conditionWind( V3 exteriorMps, V3 gravityMps2, float airKgM3 = 0.f ) {
		if ( !within( exteriorMps, 200.f ) || !within( gravityMps2, 1.e4f ) )
			return;
		if ( !( airKgM3 >= 0 && airKgM3 <= 10.f ) )
			return;
		setWind( exteriorMps, airKgM3 );
		if ( swell_ || !forcing_ )
			return;
		++revision_;
		advanceWind<true>( gravityMps2 );
	}
	// The subgrid signal is an optical slope distribution. It does not
	// move solid contacts or change the signed depth of the water column.
	water::WindSample windSample( V3 p ) const {
		water::WindSample sample;
		if ( !within( p, 1.e7f ) )
			return sample;
		const int index = column( p );
		if ( index < 0 || !( swell_ & bit( index ) ) )
			return sample;
		const Grid& g = grid_[index];
		const V2 delta = p.xy - g.box.lowCm.xy;
		const V4 incoming = exposure( g, delta * V2{ .01f / g.dx, .01f / g.dy } );
		sample.variance = simd_dot( g.wind.cardinal, incoming ) * ( g.wind.total / 63.f );
		for ( int i = 0; i < water::windModes; ++i ) {
			if ( !g.wind.variance[i] )
				continue;
			const V4 mode = carrier( g, i );
			const auto field = fluid_filter::packet( mode.xy, mode.z, anchor( g, i ), delta );
			const float power = fluid_filter::exposure( incoming, mode.xy );
			const float amp = mode.w * std::sqrt( power );
			sample.heightCm += amp * field.value;
			sample.slope += amp * field.slope;
			const float k = basis_.waveNumberRadM( i );
			sample.energyJm2 +=
				power * g.wind.variance[i] *
				( g.box.densityKgM3 * g.wind.restoringGravity / ( k * k ) + response( g ).tensionNm );
		}
		return sample;
	}
	// Idle fields require no work. A dry probe that was near the surface
	// retains at most one interval of input history for its entry speed.
	// Use the actual excursion of this submission, including driven bodies.
	// Every rendered long-wave interpolant is a convex combination of heads.
	float gridBoundCm() const noexcept {
		float bound = 0;
		for ( int i = 0; i < size_; ++i ) {
			const auto& g = grid_[i];
			const float supported = drawGrid( g ) ? g.boundCm() : 0.f;
			bound = std::max( bound, supported + g.gravity.sea.state.envelopeCm );
		}
		return bound == 0.f ? 0.f : bound * ( 1.f + 8.f * std::numeric_limits<float>::epsilon() );
	}
	bool active() const { return ( active_ | detail_ | swell_ | rainfall_.visible ) != 0; }
	bool needsStep( V3 gravityMps2 ) const {
		return active() || forcing_ || traction_ || rainfall_.receiving() || field_.state.drops.strikes ||
			   field_.state.drops.walls.count || thisCount_ || lastCount_ ||
			   ( size_ && within( gravityMps2, 1.e4f ) && simd_any( gravityMps2 != gravity_ ) );
	}
	uint64_t revision() const { return revision_; }
	template <class Wake> void drainWakeBounds( Wake&& callback ) {
		for ( int i = 0; i < changeCount_; ++i )
			callback( changes_[i].area );
		changeCount_ = 0;
	}
	void removeBody( uint64_t id ) {
		const int i = resting( id );
		if ( i < 0 )
			return;
		displaced( rests_[i] );
		rests_[i] = rests_[--restCount_];
		++revision_;
	}
	// Receive the rigid solver's sleep edge after its last half-kick.
	// No polling of sleeping bodies or per-frame exclusion replay.
	void sleep( const Body& b ) {
		if ( !b.asleep || !b.id || !within( b.positionCm, 1.e7f ) )
			return;
		const int old = resting( b.id );
		if ( old >= 0 ) {
			if ( simd_all( rests_[old].p == b.positionCm ) )
				return;
			removeBody( b.id );
		}
		const float radius =
			b.shape.kind == Geometry::Sphere ? b.shape.halfCm.x : simd_reduce_max( b.shape.halfCm );
		const int index = column( b.positionCm, simd_length( b.shape.halfCm ) );
		if ( index < 0 )
			return;
		const Grid& g = grid_[index];
		const auto sample = query( g, b.positionCm );
		rigid::check( b );
		if ( !sample.valid )
			return;
		const auto cut = water::section( b, sample.surfaceCm, g.box.lowCm.z );
		if ( cut.fraction <= 0 )
			return;
		if ( restCount_ == int( rests_.size() ) )
			throw std::length_error( "Sleeping water body capacity exceeded" );
		const bool applied = std::find( applied_.begin(), applied_.begin() + appliedCount_, b.id ) !=
							 applied_.begin() + appliedCount_;
		const AtRest r{ b.id, b.positionCm, radius, cut.fraction * volumeM3( b.shape ), index, applied };
		rests_[restCount_++] = r;
		displaced( r );
		++revision_;
	}
	// Valid above a column as well as inside it. Positive depth means wet.
	FluidSample sample( V3 pCm ) const {
		if ( !within( pCm, 1.e7f ) )
			return {};
		const int i = column( pCm );
		return i < 0 ? FluidSample{} : query( grid_[i], pCm );
	}

	// Trace the lower pole up to the first solid contact supplied by the
	// caller. The frozen hydraulic surface is piecewise bilinear with the
	// same open-mouth continuation as sample(). Optical waves carry no mass.
	water::Entry entry( V3 fromCm, V3 toCm, float radiusCm,
						water::Arrival kind = water::Arrival::Contact ) const {
		water::Entry hit{};
		if ( !size_ || !within( fromCm, 1.e7f ) || !within( toCm, 1.e7f ) ||
			 !( radiusCm > 0 && radiusCm <= 2.e5f ) )
			return hit;
		const V3 delta = toCm - fromCm, low = simd_min( fromCm, toCm ), high = simd_max( fromCm, toCm );
		for ( int i = 0; i < size_; ++i ) {
			const Grid& g = grid_[i];
			const auto& box = g.box;
			if ( ( !g.hasLiquid && !g.neighbours && kind == water::Arrival::Contact ) ||
				 high.z + radiusCm < box.lowCm.z || simd_any( high.xy < box.lowCm.xy ) ||
				 simd_any( low.xy > box.highCm.xy ) )
				continue;
			// Interpolation can involve the two mouths at a corner.
			float bound = g.boundCm();
			for ( uint64_t m = g.neighbours; m; m &= m - 1 )
				bound = std::max( bound, grid_[std::countr_zero( m )].boundCm() );
			if ( low.z - radiusCm > box.highCm.z + 3.f * bound )
				continue;
			water::Interval clip;
			if ( !clip.clip( fromCm.x, delta.x, box.lowCm.x, box.highCm.x ) ||
				 !clip.clip( fromCm.y, delta.y, box.lowCm.y, box.highCm.y ) ||
				 ( hit.reach && clip.begin >= hit.fraction ) )
				continue;
			const auto position = [&]( double t ) {
				V3 p = fromCm + delta * float( t );
				p.xy = simd_clamp( p.xy, box.lowCm.xy, box.highCm.xy );
				return p;
			};
			const auto gap = [&]( double t ) {
				const V3 p = position( t );
				return double( fromCm.z ) + double( delta.z ) * t - radiusCm - query( g, p ).surfaceCm;
			};
			const auto store = [&]( double t ) {
				if ( hit.reach && float( t ) >= hit.fraction )
					return;
				V3 p = position( t );
				const auto s = query( g, p );
				if ( !s.valid )
					return;
				if ( kind == water::Arrival::Contact && s.surfaceCm <= box.lowCm.z )
					return;
				p.z = s.surfaceCm;
				hit = { box.id, p, s.currentMps, float( t ), s.densityKgM3 };
			};
			double a = clip.begin, b = clip.end;
			double start = gap( a );
			// If the last hydraulic solve lifted a surface into a tracer,
			// accept an existing overlap only while approaching the water.
			if ( start < 0 && start >= -2. * radiusCm && delta.z < 0 ) {
				store( a );
				continue;
			}
			if ( !bound || ( delta.x == 0 && delta.y == 0 ) ) {
				if ( start >= 0 && delta.z < 0 ) {
					const double t = a - start / delta.z;
					if ( t <= b )
						store( t );
				}
				continue;
			}
			water::Cut x( g.x( fromCm.x ), delta.x * ( .01 / g.dx ), a );
			water::Cut y( g.y( fromCm.y ), delta.y * ( .01 / g.dy ), a );
			for ( int n = 0; n <= g.nx + g.ny + 2 && a < b; ++n ) {
				const double next = std::min( { x.next, y.next, b } );
				const double end = gap( next );
				const double u = water::firstEntry( start, gap( .5 * ( a + next ) ), end );
				if ( u <= 1 ) {
					store( a + u * ( next - a ) );
					break;
				}
				if ( x.next <= next )
					x.next += x.step;
				if ( y.next <= next )
					y.next += y.step;
				a = next;
				start = end;
			}
		}
		return hit;
	}

	// A returned parcel can wet an open dry bed. A free collision query
	// still ignores the same dry reach.
	water::Entry delivery( V3 start, V3 end, float radiusCm ) const {
		return entry( start, end, radiusCm, water::Arrival::Supply );
	}

private:
	static float endpointBand( float radius, float start, float extent, float contact ) {
		return 4.f * std::numeric_limits<float>::epsilon() *
			   std::max( { radius, std::abs( start ), std::abs( extent ), std::abs( contact ) } );
	}
	static bool nearEnd( const water::Entry& liquid, V3 from, V3 end, float r, float contactZ ) {
		const float band = endpointBand( r, from.z, end.z, contactZ );
		const float tail = 1.f - liquid.fraction;
		return tail <= 0 || simd_length_squared( ( end - from ) * tail ) <= band * band;
	}
	static bool atEndpoint( const water::Entry& liquid, const Collision& solid, V3 from, V3 end, float r ) {
		if ( !liquid.reach )
			return true;
		const auto band = endpointBand( r, from.z, end.z, solid.pointCm.z );
		const double bottom = double( solid.pointCm.z ) + ( double( solid.normal.z ) - 1. ) * r;
		return bottom + band >= liquid.pointCm.z && nearEnd( liquid, from, end, r, solid.pointCm.z );
	}
	// A bed is owned by an explicit solid. The contact must also lie on
	// the exposed free surface of a dry cell. Const ownership may be
	// queried inside an independent trajectory job.
	template <class Registry>
	water::Entry exposedBed( V3 from, float radius, const Collision& solid, const Registry& registry ) const {
		if ( !solid.b || !( solid.relativeMps.z < 0 ) ||
			 solid.normal.z < 1.f - std::numeric_limits<float>::epsilon() )
			return {};
		const auto p = solid.pointCm;
		const auto band = endpointBand( radius, from.z, p.z, p.z );
		if ( from.z + band < p.z + radius )
			return {};
		for ( int i = 0; i < size_; ++i ) {
			const auto& g = grid_[i];
			if ( std::abs( p.z - g.box.lowCm.z ) > band || cellAt( g, p ) < 0 )
				continue;
			const auto id = g.box.id;
			if constexpr ( requires { registry.ownsBed( id, solid.b ); } ) {
				if ( !registry.ownsBed( id, solid.b ) )
					continue;
			} else if ( solid.b != id )
				continue;
			const auto sample = query( g, p );
			if ( !sample.valid || sample.surfaceCm != g.box.lowCm.z )
				continue;
			return { id, V3{ p.x, p.y, sample.surfaceCm }, sample.currentMps, 1.f, sample.densityKgM3 };
		}
		return {};
	}

public:
	// Fractions on rigid casts are absolute in this interval. The wet
	// query uses the clipped segment and the screen uses the full drift.
	// Return the same elapsed fraction to both transport owners.
	struct Interception {
		water::Entry liquid{};
		Collision solid{};
		Shelter::UpperHit panel{};
		float progress{};
	};
	template <class Registry, class Query>
	Interception intercept( V3 from, V3 to, float radius, const Collision& first, float start, float end,
							const Shelter* panels, const Registry& registry, const Query& next ) const {
		const auto local = [&]( const Collision& c ) {
			return c.b ? std::clamp( ( c.fraction - start ) / ( end - start ), 0.f, 1.f ) : 1.f;
		};
		const auto panel = panels ? panels->sweepUpper( from, to, radius ) : Shelter::UpperHit{};
		const auto panelTime = std::lerp( start, end, panel.fraction );
		// Coincident authored triangles may share an actual solid. Keep its
		// receiver and motion unless it is only the owned dry bed.
		const bool roof = panel && ( !first.b || std::nextafter( panelTime, end ) < first.fraction );
		const float clip = roof ? panel.fraction : local( first );
		const V3 last = from + ( to - from ) * clip;
		auto liquid = delivery( from, last, radius );
		const auto waterAt = [&]( float stop ) {
			const float progress = clip * liquid.fraction;
			liquid.fraction = std::lerp( start, stop, liquid.fraction );
			return Interception{ liquid, {}, {}, progress };
		};
		if ( roof ) {
			if ( liquid.reach && !nearEnd( liquid, from, last, radius, panel.pointCm.z ) )
				return waterAt( panelTime );
			return { {}, {}, panel, clip };
		}
		if ( !first.b ) {
			if ( liquid.reach )
				return waterAt( end );
			return { {}, {}, {}, 1.f };
		}
		if ( !atEndpoint( liquid, first, from, last, radius ) )
			return waterAt( first.fraction );
		liquid = exposedBed( from, radius, first, registry );
		if ( !liquid.reach )
			return { {}, first, {}, clip };
		// A deterministic rigid tie can hide a second co-planar surface.
		// The panel sweep spans the entire interval, so the replacement
		// cast uses the same full panel horizon even at the last ULP.
		const auto other = next( first.b );
		if ( other.b && other.b != first.b && other.fraction <= std::nextafter( first.fraction, end ) ) {
			return { {}, other, {}, local( other ) };
		}
		if ( panel && panelTime <= std::nextafter( first.fraction, end ) )
			return { {}, {}, panel, panel.fraction };
		return waterAt( first.fraction );
	}
	// One ordered producer for all wall faces, including simultaneous
	// disjoint packets. After admission or denial even a late event from
	// a retired page cannot be reused. No full-frame history is needed.
	bool strikeWall( const water::WallImpact& source ) {
		auto& q = field_.state.drops.walls;
		if ( !water::wall::finite( source ) || source.event <= q.last )
			return false;
		Grid* g = reach( source.reach );
		if ( !g || !( simd_dot( source.incidentMps - source.wallMps, source.normal ) < 0 ) )
			return false;
		auto event = source;
		if ( event.anchor.site >= 0 ) {
			// Face observations run before donor transport. Do not substitute
			// bulk fill viscosity for the freshly sampled mobile inventory.
			if ( !anchored( *g, event.anchor ) )
				return false;
		} else {
			if ( cellAt( *g, source.surfaceCm ) < 0 )
				return false;
			const auto here = query( *g, event.surfaceCm );
			if ( !here.valid )
				return false;
			event.surfaceCm.z = here.surfaceCm;
			const float depth = .01f * ( here.surfaceCm - g->box.lowCm.z );
			if ( !water::wall::resolve( event, depth, 0.f, here.densityKgM3, response( *g ) ) )
				return false;
		}
		q.last = source.event;
		if ( q.count == water::wall::Queue::capacity )
			return false;
		q.staged[q.count++] = event;
		return true;
	}
	std::span<const water::WallReceipt> wallReceipts() const {
		const auto& q = field_.state.drops.walls;
		return { q.receipts.data(), q.accepted };
	}
	void clearWallReceipts() { field_.state.drops.walls.accepted = 0; }
	bool hasSplashOffers() const {
		const auto& q = field_.state.drops;
		return q.strikes != 0 || q.walls.count != 0;
	}
	// A receipt is a capability for one live parcel. The material and
	// the launch state survive reach unloading and delayed retirement.
	water::Parcel parcel( water::Cargo cargo ) const {
		const auto& f = field_.state.drops.flights[cargo.id % Transfer::slots];
		if ( !cargo.id || f.cargo.id != cargo.id || f.cargo.kg != cargo.kg )
			return {};
		return f.parcel;
	}

	// An offer carries the exact, rounded radius and an immutable receipt.
	// Only Accepted moves mass. Owner order matches the body callbacks.
	template <class Admit, class Read = std::nullptr_t>
	unsigned drainSplashes( V3 gravityMps2, Admit&& admit, const Read& read = nullptr ) {
		water::AdmissionBudget budget;
		return drainSplashes( gravityMps2, admit, read, budget );
	}
	template <class Admit, class Read>
	unsigned drainSplashes( V3 gravityMps2, Admit&& admit, const Read& read, water::AdmissionBudget& budget ) {
		if ( !within( gravityMps2, 1.e4f ) )
			throw std::invalid_argument( "Invalid spray gravity" );
		auto& q = field_.state.drops;
		const unsigned count = q.strikes;
		q.strikes = 0;
		auto& [offers, trials] = budget;
		unsigned accepted = 0;
		for ( unsigned i = 0; i < count; ++i ) {
			const Strike h = q.pending[i];
			auto reaction = h.reactionNs;
			if ( auto* owner = reach( h.reach ); owner && q.space() && offers < Transfer::offersPerInterval &&
												 trials < Transfer::trialsPerInterval ) {
				const auto source = draw( *owner, h.surfaceCm, -1, read, true );
				accepted += eject( h, gravityMps2, admit, offers, trials, reaction, source );
			}
			finishPressure( h, reaction );
		}
		auto& walls = q.walls;
		walls.accepted = 0;
		const auto wallCount = walls.count;
		walls.count = 0;
		for ( unsigned i = 0; i < wallCount && offers < Transfer::offersPerInterval &&
							  trials < Transfer::trialsPerInterval && q.space();
			  ++i ) {
			const auto& x = walls.staged[i];
			auto* owner = reach( x.reach );
			if ( !owner )
				continue;
			if ( x.anchor.site >= 0 && !anchored( *owner, x.anchor ) )
				continue;
			const V3 point = x.anchor.site < 0 ? x.surfaceCm : x.anchor.supportCm;
			const auto here = query( *owner, point );
			if ( !here.valid || here.surfaceCm <= owner->box.lowCm.z )
				continue;
			const auto source = draw( *owner, point, x.anchor.site, read );
			if ( !source.density )
				continue;
			const auto d = .01f * ( here.surfaceCm - owner->box.lowCm.z );
			const auto jet = water::wall::resolve( x, d, std::max( 0.f, -gravityMps2.z ),
												   source.parcel.densityKgM3, source.response );
			if ( !jet )
				continue;
			Strike h{};
			h.id = x.event;
			h.owner = h.reach = x.reach;
			h.centreCm = h.surfaceCm = x.surfaceCm;
			h.radiusCm = jet.radiusCm;
			h.start = x.fraction;
			h.flowMps = x.wallMps;
			h.slipMps = x.incidentMps - x.wallMps;
			water::WallReceipt result{};
			result.event = x.event;
			result.receiver = x.receiver;
			result.reach = x.reach;
			result.surfaceCm = x.surfaceCm;
			result.fraction = x.fraction;
			V3 unused{};
			const auto launched = eject( h, gravityMps2, admit, offers, trials, unused, source, &jet, &result );
			if ( !launched )
				continue;
			walls.receipts[walls.accepted++] = result;
			accepted += launched;
		}
		return accepted;
	}

private:
	friend class Particles;
	// Exactly one trajectory consumes this immutable inventory. Only
	// private disjoint work records are written during the shared batch.
	water::GasWork planHeat( water::Cargo cargo, const gas::Ambient& air, float begin, float end,
							 V3 velocityMps, V3 windMps ) const {
		const auto& t = field_.state.drops.flights[cargo.id % Transfer::slots];
		if ( !cargo.id || t.cargo.id != cargo.id || t.cargo.kg != cargo.kg || t.held )
			throw std::logic_error( "Stale spray transfer" );
		return water::planHeat( { cargo, t.parcel, t.radiusCm }, t.condensed, air, begin, end, velocityMps,
								windMps );
	}
	// The gas consumer receives each signed receipt exactly once, before
	// any solid or liquid can claim the residual. Held matter cannot fly.
	template <class Exchange>
	water::Suspended commitHeat( water::Cargo cargo, const water::GasWork& work, float begin, float end,
								 V3 pointCm, V3 velocityMps, const Exchange& consume ) {
		auto& q = field_.state.drops;
		auto& t = q.flights[cargo.id % Transfer::slots];
		if ( !cargo.id || t.cargo.id != cargo.id || t.cargo.kg != cargo.kg || t.held )
			throw std::logic_error( "Stale spray transfer" );
		const water::Suspended current{ cargo, t.parcel, t.radiusCm };
		auto receipt = water::thermalReceipt( current, t.condensed, work, begin, end, pointCm, velocityMps );
		if ( !receipt.issued.id )
			return current;
		if ( t.history.birthS >= 0. ) {
			receipt.vaporBirthKgS = t.history.birthS * receipt.vaporKg;
			receipt.vaporOriginalKg = t.history.original * receipt.vaporKg;
		}
		const auto kg = receipt.remaining.kg;
		const float r =
			kg ? float( 100. * std::cbrt( .75 * kg / ( std::numbers::pi * receipt.end.densityKgM3 ) ) ) : 0.f;
		if ( kg && !( r > 0.f && std::isfinite( r ) ) )
			throw std::logic_error( "Invalid condensed radius" );
		q.evaporatedKg += receipt.vaporKg;
		q.vaporJ += receipt.vaporJ;
		q.gasHeatJ += receipt.heatJ;
		if ( !kg )
			q.retire( cargo, false );
		else {
			q.airborneKg += kg - cargo.kg;
			t.condensed = receipt.after;
			t.parcel = receipt.end;
			t.cargo = receipt.remaining;
			t.radiusCm = r;
		}
		consume( receipt );
		return { receipt.remaining, receipt.end, r };
	}

public:
	template <class Exchange>
	water::Suspended exchangeGas( water::Cargo cargo, const gas::Ambient& air, float begin, float end,
								  V3 pointCm, V3 velocityMps, V3 windMps, const Exchange& consume ) {
		const auto work = planHeat( cargo, air, begin, end, velocityMps, windMps );
		return commitHeat( cargo, work, begin, end, pointCm, velocityMps, consume );
	}
	// Positions use the current simulation origin. A claim or a new
	// refusal invalidates this span. A claim never targets the old page
	// implicitly, even if another receiver has reused a storage slot.
	std::span<const water::SettlementArrival> heldArrivals() const {
		const auto& q = field_.state.drops;
		return { q.held.data(), q.heldCount };
	}
	template <class Take> bool releaseHeld( water::Cargo cargo, Take&& claim ) {
		auto& q = field_.state.drops;
		const auto& f = q.flights[cargo.id % Transfer::slots];
		if ( !cargo.id || cargo.id != f.cargo.id || cargo.kg != f.cargo.kg || !f.held )
			return false;
		const auto& held = q.held[f.held - 1];
		if ( claim( held ) != water::Disposition::Transfer )
			return false;
		q.retire( cargo, true );
		return true;
	}
	// Return describes a current liquid destination, Transfer is an
	// explicit handoff or exit, and Denied parks the exact parcel.
	// All source and destination checks precede the ordered callback.
	template <class Decide>
	bool settle( water::Cargo cargo, const water::Entry& hit, V3 velocityMps, Decide&& decide,
				 uint64_t solid = 0, bool expired = false, V3 roofNormal = {} ) {
		const bool roof = simd_any( roofNormal != V3{} );
		if ( roof &&
			 ( expired || solid || hit.reach ||
			   !( roofNormal.z > 0.f && std::abs( simd_length_squared( roofNormal ) - 1.f ) < 1.e-4f ) ) )
			return false;
		auto& q = field_.state.drops;
		const auto& ticket = q.flights[cargo.id % Transfer::slots];
		if ( !cargo.id || cargo.id != ticket.cargo.id || cargo.kg != ticket.cargo.kg || ticket.held ||
			 ( solid && hit.reach ) || ( expired && ( solid || hit.reach ) ) || !within( hit.pointCm, 1.e7f ) ||
			 !within( velocityMps, 1.e4f ) || !within( hit.currentMps, 1.e4f ) ||
			 !( hit.fraction >= 0 && hit.fraction <= 1 ) )
			return false;
		const auto prepare = [&]( water::Parcel other, water::Landing landing ) {
			water::SettlementArrival result{ cargo,
											 ticket.parcel,
											 other,
											 solid ? solid : hit.reach,
											 landing,
											 hit.fraction,
											 hit.pointCm,
											 velocityMps * float( cargo.kg ),
											 ( velocityMps - hit.currentMps ) * float( cargo.kg ),
											 ticket.condensed };
			if ( ticket.history.birthS >= 0. ) {
				result.birthKgS = ticket.history.birthS * cargo.kg;
				result.originalKg = ticket.history.original * cargo.kg;
			}
			return result;
		};
		const auto finish = [&]( const water::SettlementArrival& arrival, water::Disposition result ) {
			if ( result == water::Disposition::Denied )
				q.hold( arrival );
			else if ( result == water::Disposition::Transfer )
				q.retire( cargo, true );
			else
				return false;
			return true;
		};
		if ( roof ) {
			auto a = prepare( {}, water::Landing::Roof );
			a.normal = roofNormal;
			if constexpr ( requires { decide.roofAt( hit.pointCm, roofNormal ); } )
				a.receiver = decide.roofAt( hit.pointCm, roofNormal );
			const auto& arrival = std::as_const( a );
			if ( !arrival.receiver )
				return finish( arrival, water::Disposition::Denied );
			return finish( arrival, decide( arrival ) );
		}
		if ( !hit.reach ) {
			const auto a = prepare( {}, solid	  ? water::Landing::Solid
										: expired ? water::Landing::Expired
												  : water::Landing::Exit );
			return finish( a, decide( a ) );
		}
		Grid* g = reach( hit.reach );
		if ( !g || simd_any( hit.pointCm.xy < g->box.lowCm.xy ) ||
			 simd_any( hit.pointCm.xy > g->box.highCm.xy ) )
			return false;
		const auto s = query( *g, hit.pointCm );
		if ( !s.valid )
			return false;
		// The arrival must describe the surface that is here now. A cell that
		// has warmed, or taken in other water, has a density of its own, and
		// that is the one the sweep met. If the channel was replaced since,
		// its liquid, level or current no longer answers the same.
		if ( s.densityKgM3 != hit.densityKgM3 || s.surfaceCm != hit.pointCm.z ||
			 simd_any( s.currentMps != hit.currentMps ) )
			return false;
		constexpr bool local = requires { decide.portion( hit.reach, 0, 0. ); };
		int site = cellAt( *g, hit.pointCm );
		auto st = local ? spraySite( *g, hit.pointCm, site ) : localStencil( *g, hit.pointCm, ticket.radiusCm );
		if ( !( st.area > 0. ) )
			st = visibleSupport( g, hit.pointCm, site );
		if ( !( st.area > 0. ) )
			return false;
		const auto& prop = g->liquidState.surface;
		// Without an inventory a launch is priced at the fill, whatever its
		// cell has become. Its return has to be too, or the account between
		// them never closes. With one, the drop's own density follows below.
		auto sample = prepare( { g->box.id, g->box.condition.material, prop.kelvin, prop.pressurePa,
								 g->box.densityKgM3, response( *g ).tensionNm },
							   water::Landing::Liquid );
		sample.site = site;
		sample.receiver = g->box.id;
		double density = g->box.densityKgM3;
		bool canReturn = true;
		if constexpr ( local ) {
			if ( g->liquidState.profile ) {
				// Column::arrive sums incoming volumes first. Contraction is a
				// later thermal exchange. Never charge its effect to this return.
				density = ticket.condensed.densityKgM3;
				canReturn = density > 0. && std::isfinite( density );
				// This one receiving cell may already contain a smaller
				// return from the same interval. The two-ppm withdrawal
				// reserve cannot erase material from a mixing decision.
				const auto& receiver = field_.state.cells[g->first + site];
				const double volume = mobileM( *g, receiver ) * st.area;
				// A dry target has a support but no liquid to sample. Admission
				// uses the arriving material's specific volume in this limit.
				if ( !( volume > 0. ) ) {
					sample.destination = {
						sample.receiver, g->box.condition.material, 0., prop.pressurePa, 0.f, 0.f };

				} else {
					const liquids::Portion portion = decide.portion( sample.receiver, site, volume );
					sample.resident = portion.charge;
					auto localLaw = response( *g );
					if ( !localLiquid( portion, sample.destination, localLaw ) ) {
						sample.destination = {
							sample.receiver, g->box.condition.material, 0., prop.pressurePa, 0.f, 0.f };
						canReturn = false;
					}
				}
			}
		}
		const water::SettlementArrival& arrival = sample;
		// An unavailable wet source is not an empty bed. Do not offer a
		// transfer to a mutating service unless a return can be paid.
		if ( !canReturn )
			return finish( arrival, water::Disposition::Denied );
		const auto result = decide( arrival );
		if ( result != water::Disposition::Return )
			return finish( arrival, result );
		water::Contact c{};
		c.reach = sample.receiver;
		c.densityKgM3 = float( density );
		reserve( st, c, -cargo.kg, true, density );
		q.update( sample.receiver, -cargo.kg / density );
		deposit( *g, hit.pointCm, ticket.radiusCm, 0, arrival.relativeNs, 0., false, local ? &st : nullptr );
		q.retire( cargo, false );
		return true;
	}
	bool settle( water::Cargo cargo, const water::Entry& hit, V3 velocityMps ) {
		return settle( cargo, hit, velocityMps, water::SameMaterial{} );
	}

	// A true receipt transfers the full offered volume from precipitation
	// or upstream drainage into rainM3 plus overflow in runoffM3. A false
	// receipt leaves it with the sender. Return tracked spray via settle().
	bool disturb( V3 pCm, V3 impulseNs, float radiusCm, double incomingM3 = 0.f ) {
		if ( !within( pCm, 1.e7f ) || !within( impulseNs, 1.e8f ) || !( radiusCm > 0 && radiusCm <= 2.e5f ) ||
			 !( incomingM3 >= 0 && incomingM3 <= 1.e6f ) ||
			 ( incomingM3 == 0 && simd_all( impulseNs == V3{} ) ) )
			return false;
		const int i = column( pCm, radiusCm );
		if ( i < 0 )
			return false;
		Grid& g = grid_[i];
		const auto contact = query( g, pCm );
		if ( !contact.valid )
			return false;
		if ( incomingM3 == 0. && contact.surfaceCm <= g.box.lowCm.z )
			return false;
		const float depthCm = contact.depthCm;
		if ( depthCm < -radiusCm || ( incomingM3 > 0.f && depthCm > radiusCm ) )
			return false;
		return deposit( g, pCm, radiusCm, 0.f, impulseNs, incomingM3 );
	}

	// Read-only presence for a known segment. This never books a driver
	// slot or applies a second force. A stationary placement uses from=to.
	water::Transit transit( V3 fromCm, V3 toCm, float radiusCm ) const {
		DrivePath load;
		return trace( fromCm, toCm, radiusCm, false, load );
	}
	// A producer with exact previous and current physics samples
	// does not need dry history in the liquid. Crossing and reaction use
	// the same one-interval sample. Admission is final before any force.
	water::Transit drive( uint64_t id, V3 fromCm, V3 toCm, float radiusCm ) {
		return driveSegment( id, fromCm, toCm, radiusCm, false );
	}
	// Single-sample clients retain one near-surface predecessor. A missing
	// ID or discontinuity starts with zero swept velocity at the endpoint.
	water::Transit drive( uint64_t id, V3 pCm, float radiusCm, bool continuous = true ) {
		V3 start = pCm;
		if ( continuous )
			for ( int i = 0; i < lastCount_; ++i )
				if ( previous_[i].id == id ) {
					start = previous_[i].p;
					break;
				}
		return driveSegment( id, start, pCm, radiusCm, true );
	}

private:
	water::Transit driveSegment( uint64_t id, V3 start, V3 pCm, float radiusCm, bool remember ) {
		if ( !id )
			return { water::TransitState::Invalid };
		for ( int i = 0; i < thisCount_; ++i )
			if ( current_[i].id == id )
				return { water::TransitState::Duplicate };
		DrivePath load;
		const auto observed = trace( start, pCm, radiusCm, remember, load );
		if ( observed.state != water::TransitState::Wet && !load.nearby )
			return observed;
		if ( thisCount_ == maxDrivers )
			return { water::TransitState::Capacity };
		current_[thisCount_++] = { id, pCm };
		if ( observed.state != water::TransitState::Wet )
			return observed;
		const auto& probe = load.probe;
		const auto& c = load.crossing;
		const auto at = load.endIndex;
		const float r = .01f * radiusCm;
		const float full = 4.f / 3.f * std::numbers::pi_v<float> * r * r * r;
		const float endVolume = load.endFraction * full;

		const V3 slip = ( pCm - start ) * ( .01f / SimulationTick ) - c.sample.currentMps;
		const float speed = simd_length( slip );
		float drag = 0;
		if ( speed > 0 ) {
			const auto resistance =
				c.path.drag( probe, slip / speed, speed, c.sample.densityKgM3, response( grid_[c.index] ) );
			drag =
				std::min( resistance * c.path.seconds(), c.path.mean.fraction * full * c.sample.densityKgM3 );
		}
		V3 reaction = slip * drag;
		const float hit = c.path.entryImpulse( -slip.z, 0.f, c.sample.densityKgM3 );
		reaction.z -= hit;
		if ( hit > 0 )
			pressure( id, start, pCm, radiusCm, radiusCm, grid_[endVolume > 0 ? at : c.index],
					  endVolume > 0 ? pCm : c.path.centreCm, radiusCm, slip, reaction, hit, -slip.z, 0.f,
					  c.path.entrainedGainM3 * c.sample.densityKgM3 );
		if ( endVolume > 0 )
			deposit( grid_[at], pCm, radiusCm, endVolume, reaction );
		else if ( hit > 0 || simd_any( reaction != V3{} ) )
			deposit( grid_[c.index], c.path.centreCm, radiusCm, 0, reaction );
		return observed;
	}

public:
	// The optional pore owner receives one ordered, pre-force sample
	// and returns net kilograms accepted into the solid. It owns mass,
	// uptake momentum and evaporation. Only release into liquid enters
	// this field. Dry evaporation must return zero liquid exchange.
	void apply( Body& b, V3 gravityMps2 ) { apply( b, gravityMps2, nullptr ); }
	template <class Exchange> void apply( Body& b, V3 gravityMps2, Exchange&& pore ) {
		if ( !within( b.positionCm, 1.e7f ) || !within( b.velocityMps, 1.e4f ) ||
			 !within( gravityMps2, 1.e4f ) )
			return;
		if ( !b.asleep && restCount_ )
			removeBody( b.id );
		Body mid = b;
		if ( size_ && b.shape.kind == Geometry::Box )
			mid.rotation = rigid::rotate( b.rotation, b.angularRadS * ( .5f * SimulationTick ) );
		const V3 end = b.positionCm + b.velocityMps * ( 100.f * SimulationTick );
		Crossing c;
		constexpr bool exchange = !std::is_same_v<std::remove_cvref_t<Exchange>, std::nullptr_t>;
		if ( !crossing( mid, end, c ) ) {
			if ( !b.asleep && b.wetness > 0 )
				b.wetness = water::film( b, 0, gravityMps2, response() );
			if constexpr ( exchange ) {
				const water::Contact dry{};
				if ( pore( b, dry ) != 0 )
					throw std::domain_error( "Dry body cannot exchange liquid" );
			}
			return;
		}
		rigid::check( b );
		Grid& g = grid_[c.index];
		const auto& s = c.sample;
		const auto& path = c.path;
		const V3 centre = path.centreCm;
		const auto fluidHere = localAt( g, centre ).apply( g.liquidState );
		const V3 arm = path.mean.momentM / path.mean.fraction;
		const V3 h = b.shape.halfCm;
		const float radius = b.shape.kind == Geometry::Sphere ? h.x : simd_reduce_max( h );
		const float immersed = path.mean.fraction * volumeM3( b.shape );
		const float volume = immersed * path.wetShare;
		if ( !b.asleep )
			b.wetness = water::film( b, path.peakFraction, gravityMps2, fluidHere.response );
		else
			b.wetness = std::max( b.wetness, std::sqrt( path.peakFraction ) );
		const auto stencil = footprint( g, centre, radius );
		double transfer = 0;
		if constexpr ( exchange ) {
			const water::Contact contact{
				g.box.id, centre + 100.f * arm, s.currentMps, path.mean.fraction, path.seconds(), s.densityKgM3,
				immersed, available( stencil ), centre,		  s.surfaceCm,		  g.box.lowCm.z };
			transfer = pore( b, contact );
			reserve( stencil, contact, transfer );
		}
		// The material callback may have changed both velocity and inertia.
		// Integrate linear hydrostatic density about the centroid
		// of the actual displaced section. The mass ledger uses the
		// free-surface reference volume, not the local compression.
		const double centreDepth = .01 * ( double( s.surfaceCm ) - centre.z ) - arm.z;
		const double forceDepth = std::clamp( centreDepth, 0., s.mobileDepthM );
		const auto liquidDensity = fluidHere.column( forceDepth, std::max( 0.f, -gravityMps2.z ) ).densityKgM3;
		const float mass = massKg( b ), displaced = volume * float( liquidDensity );
		const V4 orientation = mid.rotation;
		mid = b;
		mid.positionCm = centre;
		mid.rotation = orientation;
		const V3 buoyancy = -gravityMps2 * ( displaced * SimulationTick );
		const float spin = simd_length( b.angularRadS );
		const float angular = spin > 0 ? water::angularResistance( b, spin, path.mean.fraction,
																   float( liquidDensity ), fluidHere.response )
									   : 0;
		const V3 damped = b.angularRadS / ( 1.f + path.seconds() * angular );
		const V3 relative = s.currentMps - b.velocityMps - simd_cross( damped, arm );
		const float speed = simd_length( relative );
		if ( b.asleep && transfer == 0 && displaced <= mass * 1.01f && speed < .06f &&
			 simd_length_squared( inverseInertia( mid, simd_cross( arm, buoyancy ) ) ) < .0025f ) {
			sleep( b );
			return;
		}
		if ( b.asleep ) {
			removeBody( b.id );
			b.asleep = false;
			b.sleepTicks = 0;
		}
		const V3 driveNs = gravityMps2 * ( ( mass - displaced ) * SimulationTick );
		V3 drag = path.bodyDrag( mid, end, arm, relative, speed, mass, driveNs, float( liquidDensity ),
								 fluidHere.response );
		// Apply entry resistance to the remaining normal slip only,
		// including the change of contact speed from the drag torque.
		// No positive work is returned as the entrained area shrinks.
		float entryNs = 0, downward = 0, inverseNormal = 0;
		if ( path.entrainedGainM3 > 0 && relative.z > 0 ) {
			const V3 lever = simd_cross( arm, V3{ 0, 0, 1 } );
			inverseNormal = 1.f / mass + simd_dot( lever, inverseInertia( mid, lever ) );
			const V3 spinChange = inverseInertia( mid, simd_cross( arm, drag ) );
			downward = relative.z - drag.z / mass - simd_dot( lever, spinChange );
			entryNs = path.entryImpulse( downward, inverseNormal, s.densityKgM3 );
			drag.z += entryNs;
		}
		// The porous owner releases a uniform share of comoving mass.
		// Bulk return has no net spin-induced linear momentum.
		V3 reaction = ( s.currentMps - b.velocityMps ) * float( std::min( 0., transfer ) ) - drag;
		if ( entryNs > 0 )
			pressure( b.id, b.positionCm, end, water::verticalRadiusCm( mid ),
					  b.shape.kind == Geometry::Sphere ? radius : simd_length( h ), g, centre, radius,
					  -relative, reaction, entryNs, downward, inverseNormal,
					  path.entrainedGainM3 * s.densityKgM3 );
		b.angularRadS = damped + inverseInertia( mid, simd_cross( arm, drag + buoyancy ) );
		b.velocityMps += ( drag + buoyancy ) / mass;
		deposit( g, centre, radius, volume, reaction, 0, false, &stencil );
		if ( appliedCount_ < int( applied_.size() ) )
			applied_[appliedCount_++] = b.id;
	}

	// These values are immutable observations. The static boundary has
	// already received blocked deposits. The incident momentum below
	// describes the approaching flow, not a second kick or a mass grant.
	struct WetSide {
		uint64_t reach{};
		int site = -1;
		V3 supportCm{}, velocityMps{}, approachingMps{}, normal{}, centreCm{};
		float relativeLevelCm{}, depthM{}, densityKgM3{}, speedMps{}, widthM{};
		double incidentNs{};
		bool wet{};
	};
	struct FaceSample {
		uint64_t reach{}, peer{};
		int x{}, y{};
		bool valid{}, north{};
		water::HydraulicPage::Face gate{};
		V3 midpointCm{}, skinOriginCm{}, normal{}, centreCm{};
		water::Skin skin{};
		float speedMps{}, widthM{}, relativeLevelCm{};
		double incidentNs{};
		WetSide lower{}, upper{};
	};

private:
	FaceSample faceSample( const Grid& g, int x, int y, bool north ) const {
		FaceSample s;
		const int d = north ? 1 : 0;
		if ( x >= g.nx || y >= g.ny || x < -( 1 - d ) || y < -d )
			return s;
		const bool start = x < 0 || y < 0;
		const bool last = north ? y + 1 == g.ny : x + 1 == g.nx;
		const int link = north ? g.top : g.right;
		const auto* partner = !last ? &g : ( link < 0 ? nullptr : &grid_[link] );
		const Grid* nearSide = start ? nullptr : &g;
		const int px = last && !north ? 0 : x + 1 - d, py = last && north ? 0 : y + d;
		if ( start ) {
			const int previous = north ? g.bottom : g.left;
			if ( previous >= 0 ) {
				const Grid& n = grid_[previous];
				return faceSample( n, north ? x : n.nx - 1, north ? n.ny - 1 : y, north );
			}
			const auto* page = g.aperture.get();
			if ( page && north && !page->south.empty() )
				s.gate = page->south[x];
			if ( page && !north && !page->west.empty() )
				s.gate = page->west[y];
			s.gate.open = 0;
		} else {
			s.gate = gateAt( g, y * g.nx + x, north );
			if ( !partner )
				s.gate.open = 0;
		}
		s.valid = true;
		s.reach = g.box.id;
		s.peer = partner ? partner->box.id : 0;
		s.north = north;
		s.x = x;
		s.y = y;
		const float u = s.gate.offset;
		s.midpointCm = V3{ g.box.lowCm.x + 100.f * g.dx * ( x + ( north ? u : 1.f ) ),
						   g.box.lowCm.y + 100.f * g.dy * ( y + ( north ? 1.f : u ) ), g.box.highCm.z };
		if ( !start && partner ) {
			const Cell& a = field_.state.cells[g.first + y * g.nx + x];
			s.speedMps = s.gate.open * ( ( north ? a.vy : a.vx ) +
										 currentAtFace( g, *partner, y * g.nx + x, d, s.gate.open ) );
		}
		if ( !s.gate.owner || s.gate.facet == water::HydraulicPage::none )
			return s;
		const Grid& host = s.gate.peer && partner ? *partner : g;
		s.skinOriginCm = V3{ host.box.lowCm.x, host.box.lowCm.y, host.box.highCm.z };
		s.skin = host.bank->facets[s.gate.facet];
		const auto& wall = host.bank->lines[s.gate.facet];
		const V2 segment = wall.b - wall.a;
		const V2 point = s.midpointCm.xy - s.skinOriginCm.xy;
		const float mix =
			std::clamp( simd_dot( point - wall.a, segment ) / simd_length_squared( segment ), 0.f, 1.f );
		const V2 fixed = wall.a + mix * segment;
		const V3 toe = s.skin.a + mix * ( s.skin.b - s.skin.a );
		const V3 top = s.skin.topA + mix * ( s.skin.topB - s.skin.topA );
		const V3 tangent = V3{ segment.x, segment.y, 0 };
		const V3 rise = top - toe;
		const V3 normal = simd_normalize( simd_cross( tangent, rise ) );
		const float projected = ( north ? g.dx : g.dy ) * s.gate.blocked;
		// Projecting a sloping obstacle into two coordinate directions
		// gives a contribution proportional to n.x² + n.y². Never
		// charge the full physical width independently on both axes.
		const float widthM = projected * std::abs( normal[d] );
		const auto side = [&]( WetSide& r, const Grid* chart, int i, int j, bool plus ) {
			if ( !chart )
				return;
			const Grid& a = *chart;
			const int at = a.first + j * a.nx + i;
			const Cell& c = field_.state.cells[at];
			const double height = mobileM( a, c );
			if ( !( height > 0 ) )
				return;
			const double displaced = a.active ? c.target : c.solid;
			r.relativeLevelCm = float( 100. * ( height + displaced - a.depth ) );
			const float level = std::clamp( r.relativeLevelCm, toe.z, top.z );
			const float depth = .01f * ( level - std::max( toe.z, -100.f * a.depth ) );
			if ( !( depth > 0 ) )
				return;
			r.depthM = std::min( float( height ), depth );
			r.densityKgM3 = a.box.densityKgM3;
			r.widthM = widthM;
			r.wet = true;
			r.reach = a.box.id;
			r.site = at - a.first;
			const V2 anchor = a.aperture ? a.aperture->cells[r.site].anchorCm
										 : V2{ 100.f * a.dx * ( i + .5f ), 100.f * a.dy * ( j + .5f ) };
			r.supportCm =
				V3{ a.box.lowCm.x + anchor.x, a.box.lowCm.y + anchor.y, a.box.highCm.z + r.relativeLevelCm };
			const float separation =
				simd_dot( V2( normal.xy ), V2( r.supportCm.xy - s.skinOriginCm.xy ) - fixed );
			const bool positive =
				separation != 0.f ? separation > 0.f : ( plus ? normal[d] >= 0 : normal[d] < 0 );
			r.normal = positive ? normal : -normal;
			const V2 contact = fixed + V2( rise.xy ) * ( level / rise.z );
			r.centreCm = s.skinOriginCm + V3{ contact.x, contact.y, level };
			r.velocityMps = accessibleMps( a, i, j );
			r.approachingMps = r.velocityMps;
			// Look upwind by half a cell. The previous velocity at the
			// obstacle itself has already been projected by its aperture.
			// Include only the pending drive of the communicating face.
			const Grid* up = &a;
			const Grid* otherChart = &a;
			const int extent = north ? a.ny : a.nx;
			const int along = north ? j : i;
			const int stride = north ? a.nx : 1;
			int index = plus ? at : at - stride;
			int other = plus ? at + stride : index;
			if ( plus && along + 1 == extent ) {
				const int next = north ? a.top : a.right;
				if ( next < 0 )
					return;
				otherChart = &grid_[next];
				other = otherChart->first + ( north ? i : j * otherChart->nx );
			}
			if ( !plus && along == 0 ) {
				const int prev = north ? a.bottom : a.left;
				if ( prev < 0 )
					return;
				up = otherChart = &grid_[prev];
				index = other = north ? south( a, i ) : west( a, j );
			}
			const Cell& driver = field_.state.cells[index];
			const Cell& adjacent = field_.state.cells[other];
			const float aperture = gateAt( *up, index - up->first, north ).open;
			if ( aperture <= 0.f || adjacent.open <= 0 )
				return;
			const float otherDepth = float( mobileM( *otherChart, adjacent ) );
			if ( !( otherDepth > 0.f ) )
				return;
			const float da = north ? a.dy : a.dx, db = north ? otherChart->dy : otherChart->dx;
			const float weight = da / ( da + db );
			const float depthFace = weight * float( height ) + ( 1.f - weight ) * otherDepth;
			if ( depthFace < std::sqrt( std::numeric_limits<float>::min() ) )
				return;
			const float brought = weight * c.supplyM + ( 1.f - weight ) * adjacent.supplyM;
			const float retained = std::max( 0.f, 1.f - brought / depthFace );
			const float pending = ( north ? driver.kickY : driver.kickX ) * a.depth / depthFace;
			const float imposed = currentAtFace( *up, plus ? *otherChart : a, index - up->first, d, aperture );
			const float u = ( north ? driver.vy : driver.vx ) * retained + imposed;
			const float pitch = std::min( { da, db, da * c.open / aperture, db * adjacent.open / aperture } );
			const float limit = .22f * pitch / SimulationTick;
			r.approachingMps[d] = aperture * std::clamp( u + pending, -limit, limit );
			r.speedMps = std::max( 0.f, -simd_dot( r.approachingMps, r.normal ) );
			r.incidentNs =
				double( r.densityKgM3 ) * widthM * r.depthM * SimulationTick * r.speedMps * r.speedMps;
		};
		side( s.lower, nearSide, x, y, false );
		side( s.upper, partner, px, py, true );
		const auto& incident =
			s.upper.wet && ( !s.lower.wet || s.upper.incidentNs > s.lower.incidentNs ) ? s.upper : s.lower;
		s.normal = incident.normal;
		s.centreCm = incident.centreCm;
		s.widthM = incident.widthM;
		s.incidentNs = incident.incidentNs;
		s.relativeLevelCm = s.lower.relativeLevelCm - s.upper.relativeLevelCm;
		return s;
	}
	template <class Fn> void visitWalls( uint64_t donors, Fn&& fn ) const {
		for ( auto candidates = donors; candidates; candidates &= candidates - 1 ) {
			const Grid& g = grid_[std::countr_zero( candidates )];
			if ( !g.aperture )
				continue;
			for ( const auto& site : g.aperture->walls ) {
				if ( !g.active ) {
					const bool seam = site.north ? site.y + 1 == g.ny : site.x + 1 == g.nx;
					const int neighbour = site.north ? g.top : g.right;
					if ( !seam || neighbour < 0 || !grid_[neighbour].active )
						continue;
				}
				const auto sample = faceSample( g, site.x, site.y, site.north );
				if ( sample.lower.wet || sample.upper.wet )
					fn( sample );
			}
		}
	}

public:
	FaceSample faceAt( uint64_t reach, int x, int y, bool north ) const {
		const auto end = grid_.begin() + size_;
		const auto found = std::lower_bound( grid_.begin(), end, reach,
											 []( const Grid& g, uint64_t id ) { return g.box.id < id; } );
		if ( found == end || found->box.id != reach )
			return {};
		return faceSample( *found, x, y, north );
	}

	struct SectionSample {
		FluidBox box{};
		int first = -1, nx{}, ny{};
		float dxM{}, dyM{}, bedCm{};
		double areaM2{}, exposedM2{};
		bool active{}, hasLiquid{};
		V3 pointCm{};
		FluidSample liquid{};
	};
	struct CellSample {
		int site = -1, index = -1;
		uint16_t sky{};
		float open{}, headCm{}, bedCm{}, surfaceCm{};
		double areaM2{}, exposedM2{}, mobileM3{}, surfacePa{}, bedPa{};
		V3 lowCm{}, highCm{}, supportCm{}, velocityMps{};
		// Row-major 4 by 4. Each component stores the actual wet plan
		// area. The corresponding sky bit selects direct precipitation.
		std::array<double, 16> wetM2{};
		water::HydraulicPage::Face west{}, east{}, south{}, north{};
	};

private:
	const Grid* observed( uint64_t id ) const {
		const auto end = grid_.begin() + size_;
		auto it = std::lower_bound( grid_.begin(), end, id,
									[]( const Grid& g, uint64_t key ) { return g.box.id < key; } );
		return it != end && it->box.id == id ? &*it : nullptr;
	}
	SectionSample sectionAt( const Grid& g, V3 p ) const {
		SectionSample s;
		s.box = g.box;
		s.first = g.first;
		s.nx = g.nx;
		s.ny = g.ny;
		s.dxM = g.dx;
		s.dyM = g.dy;
		s.bedCm = g.box.lowCm.z;
		s.areaM2 = storageM2( g );
		s.exposedM2 = receivingM2( g );
		s.active = g.active;
		s.hasLiquid = g.hasLiquid;
		s.pointCm = p;
		if ( within( p, 1.e7f ) && covers( g, p ) )
			s.liquid = query( g, p );
		return s;
	}

public:
	SectionSample sectionAt( uint64_t id, V3 pointCm ) const {
		const Grid* g = observed( id );
		return g ? sectionAt( *g, pointCm ) : SectionSample{};
	}
	SectionSample sectionAt( uint64_t id ) const {
		const Grid* g = observed( id );
		return g ? sectionAt( *g, .5f * ( g->box.lowCm + g->box.highCm ) ) : SectionSample{};
	}
	CellSample cellAt( uint64_t id, int x, int y ) const {
		const Grid* found = observed( id );
		if ( !found || x < 0 || x >= found->nx || y < 0 || y >= found->ny )
			return {};
		const Grid& g = *found;
		CellSample s;
		s.site = y * g.nx + x;
		s.index = g.first + s.site;
		const auto& c = field_.state.cells[s.index];
		const auto* q = g.aperture ? &g.aperture->cells[s.site] : nullptr;
		s.sky = c.sky;
		s.open = c.open;
		s.areaM2 = openAreaM2( g, c );
		s.exposedM2 = exposedFraction( g, c, s.site ) * s.areaM2;
		s.mobileM3 = mobileM( g, c ) * s.areaM2;
		s.bedCm = g.box.lowCm.z;
		s.headCm = c.open > 0 ? float( 100. * ( double( c.head() ) + g.uniformM ) ) : -100.f * g.depth;
		s.surfaceCm = s.mobileM3 > 0. ? std::max( s.bedCm, g.box.highCm.z + s.headCm ) : s.bedCm;
		s.lowCm = V3{ g.box.lowCm.x + 100.f * x * g.dx, g.box.lowCm.y + 100.f * y * g.dy, s.bedCm };
		s.highCm = V3{ x + 1 < g.nx ? s.lowCm.x + 100.f * g.dx : g.box.highCm.x,
					   y + 1 < g.ny ? s.lowCm.y + 100.f * g.dy : g.box.highCm.y, s.surfaceCm };
		const V2 anchor = q ? q->anchorCm : V2{ 100.f * g.dx * ( x + .5f ), 100.f * g.dy * ( y + .5f ) };
		s.supportCm = V3{ g.box.lowCm.x + anchor.x, g.box.lowCm.y + anchor.y, s.surfaceCm };
		s.velocityMps = accessibleMps( g, x, y );
		if ( s.areaM2 > 0 ) {
			s.surfacePa = g.liquidState.surface.pressurePa;
			const float down = std::max( 0.f, -gravity_.z );
			s.bedPa = c.local.apply( g.liquidState )
						  .column( .01 * ( double( s.surfaceCm ) - s.bedCm ), down )
						  .absolutePa;
			if ( q && q->partition != water::HydraulicPage::none ) {
				const auto& slice = g.aperture->partial[q->partition];
				for ( unsigned k = 0; k < 16; ++k )
					s.wetM2[k] = slice.area[k] * s.areaM2;
			} else
				s.wetM2.fill( s.areaM2 / 16. );
		}
		s.east = gateAt( g, s.site, false );
		s.north = gateAt( g, s.site, true );
		if ( x + 1 == g.nx && g.right < 0 )
			s.east.open = 0;
		if ( y + 1 == g.ny && g.top < 0 )
			s.north.open = 0;
		if ( x > 0 )
			s.west = gateAt( g, s.site - 1, false );
		else if ( g.left >= 0 )
			s.west = gateAt( grid_[g.left], west( g, y ) - grid_[g.left].first, false );
		else if ( g.aperture && !g.aperture->west.empty() )
			s.west = g.aperture->west[y];
		else
			s.west.open = 0;
		if ( y > 0 )
			s.south = gateAt( g, s.site - g.nx, true );
		else if ( g.bottom >= 0 )
			s.south = gateAt( grid_[g.bottom], south( g, x ) - grid_[g.bottom].first, true );
		else if ( g.aperture && !g.aperture->south.empty() )
			s.south = g.aperture->south[x];
		else
			s.south.open = 0;
		return s;
	}

	// Positive transfers cross from lower to upper. A port is exterior
	// (lower.reach == 0), so positive at a port means inward. Interior
	// rates use the same canonical east/north IDs as FaceTransfer.
	struct CurrentTransfer {
		Endpoint lower{}, upper{};
		uint64_t port{};
		bool north{};
		double signedM3{}, widthM{}, depthM{}, speedMps{}, headM{};
	};
	struct CurrentBudget {
		double influxM3s{}, outfluxM3s{}, powerW{}, maxResidualM3s{};
		int iterations{}, factors{};
		size_t sites{}, faces{};
	};

private:
	using ResponseGraph = water::PassagePressure;
	static int neighbour( const Grid& g, water::Side side ) {
		switch ( side ) {
			case water::Side::West:
				return g.left;
			case water::Side::East:
				return g.right;
			case water::Side::South:
				return g.bottom;
			case water::Side::North:
				return g.top;
		}
		return -1;
	}
	static bool legalPort( const water::Port& p ) {
		return p.id && p.reach && int( p.side ) < 4 && p.startCm >= 0 && p.endCm > p.startCm &&
			   std::isfinite( p.endCm ) && std::isfinite( p.headM ) && p.supplyM3s >= 0. &&
			   std::isfinite( p.supplyM3s );
	}
	static bool accepts( const Grid& g, const water::Port& p ) {
		const int tangent = 1 - water::axis( p.side );
		return neighbour( g, p.side ) < 0 && p.endCm <= g.box.highCm[tangent] - g.box.lowCm[tangent];
	}
	// A retained event may refer to an unloaded chart. It is dormant
	// until exactly that chart and a genuine exterior face exist.
	uint64_t linkedCharts( std::span<const water::Port> ports ) const {
		uint64_t mask = 0;
		for ( const auto& p : ports ) {
			auto* g = observed( p.reach );
			if ( g && accepts( *g, p ) )
				mask |= g->connected;
		}
		return mask;
	}
	bool hasLegacyCurrent( uint64_t mask ) const {
		for ( auto m = mask; m; m &= m - 1 )
			if ( simd_any( grid_[std::countr_zero( m )].box.currentMps.xy != V2{} ) )
				return true;
		return false;
	}
	std::shared_ptr<const ResponseGraph> buildPorts( std::span<const water::Port> ports,
													 std::array<int, maxBoxes>& base ) const {
		auto graph = std::make_shared<ResponseGraph>();
		auto& plan = *graph;
		auto mask = linkedCharts( ports );
		// A stream transition may reveal a prescribed-velocity chart.
		// Never add a pressure drive to a maintained velocity field.
		for ( auto m = mask; m; m &= m - 1 ) {
			const Grid& g = grid_[std::countr_zero( m )];
			if ( simd_any( g.box.currentMps.xy != V2{} ) )
				mask &= ~g.connected;
		}
		plan.charts = mask;
		base.fill( -1 );
		std::array<double, maxBoxes> tau{};
		int count = 0;
		for ( auto m = mask; m; m &= m - 1 ) {
			const auto i = std::countr_zero( m );
			const Grid& g = grid_[i];
			base[i] = count;
			count += g.count();
			const auto& r = response( g );
			tau[i] = water::pressureMobility( g.depth, double( r.viscosityPaS ) / g.box.densityKgM3,
											  r.bulkDecayPerS );
			if ( !( tau[i] > 0 && std::isfinite( tau[i] ) ) )
				throw std::invalid_argument( "Invalid column for a pressure port" );
		}
		plan.nodes.reserve( count );
		plan.links.reserve( 2 * count + ports.size() );
		for ( auto m = mask; m; m &= m - 1 ) {
			const int i = std::countr_zero( m );
			const Grid& g = grid_[i];
			for ( int y = 0; y < g.ny; ++y )
				for ( int x = 0; x < g.nx; ++x ) {
					const int j = y * g.nx + x;
					plan.nodes.push_back( { i, j } );
					if ( field_.state.cells[g.first + j].open <= 0 )
						continue;
					for ( int d : { 0, 1 } ) {
						const bool far = d ? y + 1 == g.ny : x + 1 == g.nx;
						const int owner = far ? ( d ? g.top : g.right ) : i;
						if ( owner < 0 || base[owner] < 0 )
							continue;
						const auto& b = grid_[owner];
						const int k = far ? ( d ? x : y * b.nx ) : j + ( d ? g.nx : 1 );
						const double open = gateAt( g, j, d != 0 ).open;
						if ( !( open > 0. ) || field_.state.cells[b.first + k].open <= 0 )
							continue;
						const double width = open * double( d ? g.dx : g.dy );
						const double resistance =
							.5 * ( ( d ? g.dy : g.dx ) / tau[i] + ( d ? b.dy : b.dx ) / tau[owner] );
						plan.links.push_back( { base[i] + j, base[owner] + k, d != 0, width, g.depth,
												width * g.depth / resistance } );
					}
				}
		}
		water::HydraulicPage::Scratch scratch;
		for ( int k = 0; k < int( ports.size() ); ++k ) {
			const auto& p = ports[k];
			const auto* host = observed( p.reach );
			if ( !host || !accepts( *host, p ) )
				continue;
			const Grid& g = *host;
			const int i = int( host - grid_.data() );
			if ( base[i] < 0 )
				continue;
			const int d = water::axis( p.side );
			const bool positive = water::positive( p.side );
			const int n = d ? g.nx : g.ny;
			const double extent = double( g.box.highCm[1 - d] ) - g.box.lowCm[1 - d];
			const double start = double( p.startCm ) * n / extent, end = double( p.endCm ) * n / extent;
			const double resistance = .5 * ( d ? g.dy : g.dx ) / tau[i];
			for ( int t = std::max( int( start ), 0 ); t < n && t < end; ++t ) {
				const int x = d ? t : ( positive ? g.nx - 1 : 0 ), y = d ? ( positive ? g.ny - 1 : 0 ) : t;
				const int site = y * g.nx + x;
				if ( field_.state.cells[g.first + site].open <= 0 )
					continue;
				const double lo = std::max( 0., start - t ), hi = std::min( 1., end - t );
				const double clear =
					g.aperture ? ResponseGraph::clearWidth( g.aperture->side( g.bank.get(), x, y, d, positive ),
															lo, hi, scratch )
							   : hi - lo;
				if ( !( clear > 0 ) )
					continue;
				const double width = clear * ( d ? g.dx : g.dy );
				plan.links.push_back(
					{ base[i] + site, -1 - k, d != 0, width, g.depth, width * g.depth / resistance } );
			}
		}
		plan.solve( ports );
		// The tree repair has made a blind branch exactly idle. Compact
		// it now so changing head never walks a sealed or unstirred pool.
		std::erase_if( plan.links, []( const auto& l ) { return l.q == 0.; } );
		for ( auto& l : plan.links ) {
			auto& a = plan.nodes[l.a];
			const Grid& g = grid_[a.chart];
			const double velocity = l.q / ( l.depthM * l.widthM );
			auto& r = plan.regions[a.region];
			r.peak = std::max( r.peak, std::abs( velocity ) );
			const double perPitch = l.q / ( ( l.north ? g.dx : g.dy ) * l.depthM );
			if ( l.b >= 0 ) {
				a.velocity[l.north ? 3 : 1] += perPitch;
				plan.nodes[l.b].velocity[l.north ? 2 : 0] += perPitch;
			} else {
				const int port = -1 - l.b;
				const auto side = ports[port].side;
				a.velocity[int( side )] += ( water::positive( side ) ? perPitch : -perPitch );
				plan.ports.push_back( { port, a.region, std::max( -l.q, 0. ), std::max( l.q, 0. ) } );
			}
		}
		return graph;
	}

	// Only a material change in delivered velocity wakes supported
	// objects. Compare to the last report so sub-threshold changes
	// accumulate. A common offset of every port head is silent.
	uint64_t tideWake( size_t index ) {
		auto& f = tide_.response[index];
		const auto& region = tide_.network->regions[index];
		const double v = f.scale(), last = f.reported;
		if ( v == last )
			return 0;
		const double strength = std::abs( v - last ) * region.peak;
		if ( strength < 1.e-4 && v != 0. && last != 0. && std::signbit( v ) == std::signbit( last ) )
			return 0;
		f.reported = v == 0. ? 0. : v;
		return region.charts;
	}
	void portLimit( Grid& g, Cell& c, double change ) {
		if ( change > 0. ) {
			if ( tide_.restricted )
				tide_.reopen = true;
			return;
		}
		const int index = int( &c - field_.state.cells.data() ) - g.first;
		const auto region = tide_.network->nodes[g.currentBase + index].region;
		if ( region < 0 )
			return;
		tide_.limit( g.currentBase + index, mobileM( g, c ) * openAreaM2( g, c ), SimulationTick );
		visit( tideWake( region ), [&]( Grid& h ) { wake( h.box ); } );
	}
	void loadTide() {
		if ( !tide_.network )
			return;
		auto& state = tide_;
		const auto& plan = *state.network;
		state.response.resize( plan.regions.size() );
		state.inbound.resize( state.forcing.size() );
		state.load( std::max( 0.f, -gravity_.z ) );
		if ( state.driven )
			for ( int j = 0; j < int( plan.nodes.size() ); ++j ) {
				const auto& n = plan.nodes[j];
				if ( !( n.out > 0. ) )
					continue;
				const auto& g = grid_[n.chart];
				const auto& c = field_.state.cells[g.first + n.site];
				state.limit( j, mobileM( g, c ) * openAreaM2( g, c ), SimulationTick );
			}
		uint64_t changed = 0;
		for ( size_t i = 0; i < state.response.size(); ++i )
			changed |= tideWake( i );
		visit( changed, [&]( Grid& g ) { wake( g.box ); } );
	}
	void installPorts( std::span<const water::Port> supplied, bool preserve = false ) {
		uint64_t changes = 0;
		if ( !preserve ) {
			std::array<int, maxBoxes> base{};
			auto plan = supplied.empty() ? nullptr : buildPorts( supplied, base );
			if ( hasThroughflow() )
				for ( int i = 0; i < size_; ++i )
					if ( grid_[i].currentBase >= 0 )
						changes |= bit( i );
			tide_.response.clear();
			for ( int i = 0; i < size_; ++i )
				grid_[i].currentBase = plan ? base[i] : -1;
			tide_.network = std::move( plan );
		}
		if ( supplied.data() != tide_.forcing.data() || supplied.size() != tide_.forcing.size() )
			tide_.forcing.assign( supplied.begin(), supplied.end() );
		if ( tide_.network ) {
			loadTide();
		} else
			tide_ = {};
		visit( changes, [&]( Grid& g ) { wake( g.box ); } );
		// Surface words contain no static pressure velocity. Packet or
		// body motion will advance its own render revision on integration.
	}
	void rebindPorts() {
		if ( tide_.network )
			installPorts( tide_.forcing );
	}
	V3 meanCurrent( const Grid& g, int site ) const {
		return g.currentBase < 0 ? g.box.currentMps : tide_.mean( g.currentBase + site );
	}
	V2 packetCurrent( const Grid& g, V2 offsetCm ) const {
		if ( g.currentBase < 0 )
			return g.box.currentMps.xy;
		const int x = std::clamp( int( .01f * offsetCm.x / g.dx ), 0, g.nx - 1 );
		const int y = std::clamp( int( .01f * offsetCm.y / g.dy ), 0, g.ny - 1 );
		return meanCurrent( g, y * g.nx + x ).xy;
	}
	float currentAtFace( const Grid& g, const Grid& b, int site, int axis, float open ) const {
		if ( g.currentBase < 0 )
			return .5f * ( g.box.currentMps[axis] + b.box.currentMps[axis] );
		return open > 0.f ? float( tide_.velocity( g.currentBase + site, axis ? 3 : 1 ) / open ) : 0.f;
	}

public:
	// No ports are inferred from a chart edge. Missing resident endpoints
	// may stay registered but deliver only through actual exterior faces.
	bool setThroughflow( std::span<const water::Port> ports ) {
		if ( ports.size() > size_t( std::numeric_limits<int>::max() / 2 ) )
			return false;
		const auto order = []( const water::Port& a, const water::Port& b ) { return a.id < b.id; };
		std::vector<water::Port> sorted;
		if ( !std::is_sorted( ports.begin(), ports.end(), order ) ) {
			sorted.assign( ports.begin(), ports.end() );
			std::sort( sorted.begin(), sorted.end(), order );
			ports = sorted;
		}
		bool sameGeometry = tide_.network && tide_.forcing.size() == ports.size();
		bool equal = tide_.forcing.size() == ports.size();
		for ( size_t i = 0; i < ports.size(); ++i ) {
			const auto& p = ports[i];
			if ( !legalPort( p ) || ( i && ports[i - 1].id == p.id ) )
				return false;
			if ( sameGeometry && !tide_.forcing[i].sameBoundary( p ) )
				sameGeometry = false;
			if ( equal && tide_.forcing[i] != p )
				equal = false;
		}
		if ( equal )
			return true;
		if ( !sameGeometry ) {
			for ( size_t i = 0; i < ports.size(); ++i ) {
				const auto& p = ports[i];
				const auto* host = observed( p.reach );
				if ( host && !accepts( *host, p ) )
					return false;
				for ( size_t j = 0; j < i; ++j ) {
					const auto& b = ports[j];
					if ( p.reach == b.reach && p.side == b.side && p.endCm > b.startCm && b.endCm > p.startCm )
						return false;
				}
			}
			if ( hasLegacyCurrent( linkedCharts( ports ) ) )
				return false;
		}
		const double span = ResponseGraph::span( ports );
		if ( !std::isfinite( span ) )
			return false;
		installPorts( ports, sameGeometry && tide_.network->samePattern( ports ) );
		return true;
	}
	bool hasThroughflow() const {
		if ( !tide_.network || !tide_.driven )
			return false;
		for ( const auto& r : tide_.response )
			if ( r.scale() != 0. )
				return true;
		return false;
	}
	// Deliver one physical interval, frozen before step(). The current
	// has zero signed divergence on its own. Tracer owners combine it
	// with the signed anomaly at the same face before choosing a donor.
	template <class Receive> void visitThroughflow( Receive&& consume ) const {
		if ( !hasThroughflow() )
			return;
		const auto& network = *tide_.network;
		const auto point = [&]( int index ) {
			const auto& n = network.nodes[index];
			const auto& g = grid_[n.chart];
			const auto& cell = field_.state.cells[g.first + n.site];
			return Endpoint{ g.box.id, n.site, g.first + n.site, mobileM( g, cell ) * openAreaM2( g, cell ) };
		};
		for ( const auto& l : network.links ) {
			const auto& n = network.nodes[l.a];
			const double k = tide_.response[n.region].scale();
			if ( k == 0. )
				continue;
			CurrentTransfer event;
			event.north = l.north;
			event.depthM = l.depthM;
			event.widthM = l.widthM;
			const double rate = ( l.b >= 0 ? l.q : -l.q ) * k;
			event.signedM3 = rate * SimulationTick;
			event.speedMps = rate / ( l.widthM * l.depthM );
			if ( l.b >= 0 ) {
				event.lower = point( l.a );
				event.upper = point( l.b );
			} else {
				const auto& p = tide_.forcing[-1 - l.b];
				event.port = p.id;
				event.headM = p.headM;
				event.lower = { 0, -1, -1, 0. };
				event.upper = point( l.a );
			}
			consume( event );
		}
	}
	CurrentBudget currentBudget() const {
		CurrentBudget result;
		if ( !tide_.network )
			return result;
		const auto& plan = *tide_.network;
		result.iterations = plan.iterations;
		result.factors = plan.factors;
		result.sites = plan.nodes.size();
		result.faces = plan.links.size();
		for ( const auto& f : tide_.response )
			result.maxResidualM3s =
				std::max( result.maxResidualM3s, std::abs( f.scale() ) * plan.maxDivergence );
		if ( !hasThroughflow() )
			return result;
		// Work at a port is measured against a local reference head.
		// A common datum shift cannot inject power, even after a rebase.
		for ( const auto& l : plan.links )
			if ( l.b < 0 ) {
				const auto& n = plan.nodes[l.a];
				const auto& g = grid_[n.chart];
				const double q = -l.q * tide_.response[n.region].scale();
				if ( q > 0. )
					result.influxM3s += q;
				else
					result.outfluxM3s -= q;
				const int datum = plan.regions[n.region].datum;
				const double head = tide_.forcing[-1 - l.b].headM - tide_.forcing[datum].headM;
				result.powerW += double( g.box.densityKgM3 ) * std::max( 0.f, -gravity_.z ) * head * q;
			}
		return result;
	}

private:
	// A physical anchor belongs to its own cell. Do not borrow the
	// nearest wet cell, a bilinear neighbour or another depth layer.
	static int mouthSite( const Grid& g, double xM, double yM, V2 into = V2{}, uint64_t* seat = nullptr ) {
		V2 p = V2{ float( 100. * xM ), float( 100. * yM ) };
		if ( !( xM >= 0. && xM <= .01 * ( double( g.box.highCm.x ) - g.box.lowCm.x ) && yM >= 0. &&
				yM <= .01 * ( double( g.box.highCm.y ) - g.box.lowCm.y ) ) )
			return -1;
		// A geometric outlet can sit on the bank exactly. Accept its
		// one-sided trace only on the wet side of this actual directed
		// face. Never probe farther until a wet cell happens to appear.
		if ( seat && g.bank && ( *seat || g.bank->solid( p ) ) ) {
			uint64_t owner = 0;
			for ( size_t k = 0; k < g.bank->lines.size(); ++k ) {
				const auto [a, b] = g.bank->lines[k];
				if ( simd_any( p < simd_min( a, b ) ) || simd_any( p > simd_max( a, b ) ) )
					continue;
				const auto segment = b - a;
				const double side = water::WetBoundary::orient( a, b, p );
				if ( side != 0. ) {
					// On a tilted face, conversion of a point constructed
					// on the exact line to float can round by half an ulp
					// in each axis. Only that identified owner qualifies.
					if ( !*seat || *seat != g.bank->owners[k] )
						continue;
					const auto ulp = []( float x ) { return double( std::nextafter( x, INFINITY ) ) - x; };
					const double range =
						.5 * ( std::abs( segment.x ) * ulp( p.y ) + std::abs( segment.y ) * ulp( p.x ) );
					if ( std::abs( side ) > range )
						continue;
				}
				const V2 normal = V2{ segment.y, -segment.x };
				if ( !( simd_dot( normal, into ) > 0.f ) )
					return -1;
				if ( owner && owner != g.bank->owners[k] )
					return -1;
				owner = g.bank->owners[k];
			}
			if ( !owner || ( *seat && *seat != owner ) )
				return -1;
			*seat = owner;
			for ( int k = 0; k < 2; ++k )
				if ( into[k] != 0.f )
					p[k] = std::nextafter( p[k],
										   std::copysign( std::numeric_limits<float>::infinity(), into[k] ) );
			xM = .01 * double( p.x );
			yM = .01 * double( p.y );
			if ( simd_any( p < V2{} ) || simd_any( p > g.box.highCm.xy - g.box.lowCm.xy ) )
				return -1;
		} else if ( seat && *seat )
			return -1;
		const int u = std::clamp( int( xM / g.dx ), 0, g.nx - 1 );
		const int v = std::clamp( int( yM / g.dy ), 0, g.ny - 1 );
		const int site = v * g.nx + u;
		if ( g.aperture ) {
			const auto& patch = g.aperture->cells[site];
			if ( patch.open <= 0.f )
				return -1;
			if ( g.bank && ( g.bank->solid( p ) || g.bank->blocked( p, patch.anchorCm ) ) )
				return -1;
		}
		return site;
	}
	water::Head level( const water::Mouth& m, double originZM, bool donor ) const {
		const Grid* host = observed( m.reach );
		if ( !host || m.site < 0 || m.site >= host->count() || !( m.rimM > 0. ) ||
			 !( m.rimM <= double( std::numeric_limits<float>::max() ) / 800. ) || !std::isfinite( originZM ) )
			return {};
		const auto& g = *host;
		uint64_t owner = m.owner;
		if ( m.anchored &&
			 m.site != mouthSite( g, m.xM, m.yM, V2{ m.intoX, m.intoY }, owner ? &owner : nullptr ) )
			return {};
		const auto& c = field_.state.cells[g.first + m.site];
		const double area = openAreaM2( g, c );
		if ( !( area > 0. ) )
			return {};
		const double h = mobileM( g, c );
		const double depth = h + ( h > 0. ? c.solid : 0. );
		const double capacity = donor ? h * area : std::max( 0., m.rimM - depth ) * area;
		const double bed = originZM + .01 * double( g.box.lowCm.z );
		return { bed + depth, area, capacity, float( rho( g, c ) ), g.liquidState.surface.pressurePa };
	}
	// At the bed the stored coordinate is depth. Around the rest
	// level it is rise. Use the coordinate in which mobileTransfer
	// will actually commit, including the uniform-supply expansion.
	// No minimum amount is prescribed. The same tiny delivery may be
	// representable in one column and unrepresentable in another.
	bool resolves( const water::Mouth& mouth, double amount ) const {
		const auto* host = observed( mouth.reach );
		if ( !host || mouth.site < 0 || mouth.site >= host->count() || !std::isfinite( amount ) ||
			 amount == 0. )
			return false;
		const auto& g = *host;
		const auto& c = field_.state.cells[g.first + mouth.site];
		const double area = openAreaM2( g, c );
		if ( !( area > 0. ) )
			return false;
		const double uniform = double( c.rise ) + g.uniformM;
		const float stored = float( uniform );
		const double remainder = c.exchange + ( uniform - stored );
		const double amountM = amount / area;
		const double old = mobileM( g, c );
		const double stock = old * area;
		if ( amount <= -stock )
			return amount == -stock;
		const double next = amount < 0. ? ( stock + amount ) / area : old + amountM;
		if ( next < .5 * double( g.depth ) ) {
			if ( next == old )
				return false;
			// Match the low branch's pair of near-bed terms as well.
			const float h = float( next - g.depth );
			return double( h ) != stored || next - ( double( g.depth ) + h ) != remainder;
		}
		const double rise = double( stored ) + remainder;
		return rise + amountM != rise;
	}
	void notifyGate( const Exchange& e ) {
		if ( auto* sink = registry_.sink )
			sink->receive( e );
	}

public:
	water::Mouth mouthAt( uint64_t id, V3 pointCm, double rimM, V2 into = V2{} ) const {
		const Grid* g = observed( id );
		if ( !g || !within( pointCm, 1.e7f ) || !covers( *g, pointCm ) || !( rimM > 0. ) ||
			 !( rimM <= double( std::numeric_limits<float>::max() ) / 800. ) )
			return {};
		const double z = .01 * ( double( pointCm.z ) - g->box.lowCm.z );
		if ( z < 0. || z > rimM )
			return {};
		const double x = .01 * ( double( pointCm.x ) - g->box.lowCm.x );
		const double y = .01 * ( double( pointCm.y ) - g->box.lowCm.y );
		if ( !std::isfinite( into.x ) || !std::isfinite( into.y ) )
			return {};
		uint64_t owner = 0;
		const int site = mouthSite( *g, x, y, into, simd_any( into != V2{} ) ? &owner : nullptr );
		if ( site < 0 )
			return {};
		return water::Mouth{ id, site, rimM, x, y, true, into.x, into.y, owner };
	}
	water::Head tail( const water::Mouth& m, double originZM = 0. ) const {
		return level( m, originZM, false );
	}
	water::Head upstream( const water::Mouth& m, double originZM = 0. ) const {
		return level( m, originZM, true );
	}
	double admit( const water::Mouth& m, double offeredM3 ) const {
		if ( !( offeredM3 > 0. ) || !std::isfinite( offeredM3 ) )
			return 0.;
		const double pay = std::min( offeredM3, tail( m ).capacityM3 );
		return resolves( m, pay ) ? pay : 0.;
	}
	// The donor debits the returned amount at this same ownership barrier.
	// A passive top-up dilutes resolved momentum and never acts as heat.
	// Discharge has already changed column volume in receive(). Spend
	// only its remaining kinetic budget. Use the pressure strip's own
	// supported site. A coincident plate or adjacent pool may not steal it.
	// Momentum entering over a surveyed opening acts on the first
	// inward carrier face. The ordinary centred impact stencil would
	// divide it with the outside wall. Return the resolved dual-cell
	// kinetic change immediately before the pressure and loss interval.
	struct InwardKick {
		double dualKg{}, beforeMps{}, afterMps{};
		double impulseNs{}, kineticJ{}, wallNs{};
	};

private:
	// The nominal law is retained when there is no local pressure update.
	template <class Column>
	static double inwardMass( const Grid& g, const Column& a, const Column& b, float ha, float hb,
							  float aperture, float h ) {
		if constexpr ( requires {
						   a.local.rho;
						   b.local.rho;
					   } ) {
			if ( ( ha > 0.f && a.local.rho > 0. ) || ( hb > 0.f && b.local.rho > 0. ) ) {
				const double ma = ha > 0.f ? rho( g, a ) * ha : 0.;
				const double mb = hb > 0.f ? rho( g, b ) * hb : 0.;
				return .5 * g.area() * aperture * ( ma + mb );
			}
		}
		return g.box.densityKgM3 * g.area() * aperture * h;
	}
	InwardKick inwardDual( uint64_t id, int site, V2 into, double impulseNs, double workJ, bool edgeOnly ) {
		InwardKick out{};
		if ( !( impulseNs > 0. && workJ > 0. && std::isfinite( impulseNs + workJ ) && impulseNs <= 1.e8 ) )
			return out;
		const bool y = into.y != 0.f;
		const int d = y ? 1 : 0;
		const float sign = into[d];
		if ( std::abs( sign ) != 1.f || into[1 - d] != 0.f )
			return out;
		Grid* found = reach( id );
		if ( !found || site < 0 || site >= found->count() )
			return out;
		Grid& g = *found;
		const int width = y ? g.ny : g.nx;
		const int col = y ? site / g.nx : site % g.nx;
		if ( width < 2 || ( sign > 0.f ? col + 1 >= width : col < 1 ) ||
			 ( edgeOnly && col != ( sign > 0.f ? 0 : width - 1 ) ) )
			return out;
		const int stride = y ? g.nx : 1;
		const int first = sign > 0.f ? site : site - stride;
		Cell& a = field_.state.cells[g.first + first];
		Cell& b = field_.state.cells[g.first + first + stride];
		const float ha = float( mobileM( g, a ) ), hb = float( mobileM( g, b ) );
		const float h = .5f * ( ha + hb );
		if ( !( ( sign > 0.f ? ha : hb ) > 0.f && h > std::sqrt( std::numeric_limits<float>::min() ) ) )
			return out;
		const float aperture = a.open > 0.f && b.open > 0.f ? gateAt( g, first, y ).open : 0.f;
		out.wallNs = impulseNs * ( 1. - aperture );
		g.offeredNs[d] += sign * out.wallNs;
		g.wallNs[d] += sign * out.wallNs;
		if ( !( aperture > 0.f ) )
			return out;
		// These are the same pre-pressure storage, dilution, pending
		// impulse and width factors as face<true>. A second paid packet
		// must see the earlier packet even before normal integration.
		const float inv = 1.f / h;
		const float retained = std::max( 0.f, 1.f - .5f * ( a.supplyM + b.supplyM ) * inv );
		const float background = currentAtFace( g, g, first, d, aperture );
		float& stored = y ? a.kickY : a.kickX;
		const float prior = y ? a.vy : a.vx;
		const auto projected = [&]( float kick ) { return double( ( kick * g.depth ) * inv ); };
		const double speed = sign * ( double( background ) + double( prior ) * retained + projected( stored ) );
		const double mass = inwardMass( g, a, b, ha, hb, aperture, h );
		out.dualKg = mass;
		out.beforeMps = out.afterMps = speed;
		const float widthM = y ? g.dy : g.dx;
		const float pitch = std::min( widthM, widthM * std::min( a.open, b.open ) / aperture );
		const double limit = .22f * pitch / SimulationTick;
		const double drift = std::max( 0., speed );
		const double paid = ( 2. * workJ ) / ( drift + std::sqrt( drift * drift + 2. * workJ / mass ) );
		const double target = std::min( { impulseNs * aperture, paid, mass * ( limit - speed ) } );
		if ( !( target > 0. && mass > 0. ) )
			return out;
		// The float projection can round up even when the proposed value
		// is inside both budgets. Never declare an impulse on a stored
		// velocity which did not change.
		float next = float( double( stored ) + sign * target * h / ( mass * g.depth ) );
		for ( int i = 0; i < 8 && next != stored && std::isfinite( next ); ++i ) {
			const double delta = sign * ( projected( next ) - projected( stored ) );
			if ( !( delta > 0. ) )
				break;
			const double impulse = mass * delta;
			const double kinetic = impulse * ( speed + .5 * delta );
			if ( impulse <= target && kinetic <= workJ ) {
				stored = next;
				out.afterMps = speed + delta;
				out.impulseNs = impulse;
				out.kineticJ = kinetic;
				g.offeredNs[d] += sign * impulse;
				g.deliveredNs[d] += sign * impulse;
				activate( g );
				++revision_;
				break;
			}
			next = std::nextafter( next, stored );
		}
		return out;
	}

public:
	// Called after acceptance. A geometrically anchored mouth must still
	// address its original support and point in its agreed inward direction.
	// This is a single signed Cartesian face. A rotated opening needs a
	// funded normal decomposition before using more than one face.
	InwardKick issueInward( const water::Mouth& m, V2 into, double impulseNs, double workJ ) {
		if ( !m || !tail( m ).valid() )
			return {};
		if ( m.anchored && ( m.intoX != 0.f || m.intoY != 0.f ) ) {
			const float t = simd_dot( into, V2{ m.intoX, m.intoY } );
			if ( !( t >= 1.f - 1.e-5f && t <= 1.f + 1.e-5f ) )
				return {};
		}
		return inwardDual( m.reach, m.site, into, impulseNs, workJ, false );
	}
	InwardKick benchIssue( uint64_t id, int site, V2 into, double impulseNs, double workJ ) {
		return inwardDual( id, site, into, impulseNs, workJ, true );
	}

	double issue( const water::Mouth& m, V3 into, double impulseNs, double workJ ) {
		if ( !( m && impulseNs > 0. && workJ > 0. && std::isfinite( impulseNs ) && std::isfinite( workJ ) &&
				std::abs( simd_length_squared( into ) - 1.f ) < 1.e-5f ) )
			return 0.;
		const Grid* seen = observed( m.reach );
		if ( !seen || m.site >= seen->count() )
			return 0.;
		Grid& g = grid_[seen - grid_.data()];
		const auto c = cellAt( m.reach, m.site % g.nx, m.site / g.nx );
		if ( !( c.areaM2 > 0. && c.mobileM3 > 0. ) )
			return 0.;
		// The two pairs of half faces use the resting dual mass.
		// Cap by the smaller active mass on partial wetting. Positive
		// pre-existing velocity consumes work before accelerating.
		const double mass = std::min( c.mobileM3, double( g.depth ) * c.areaM2 ) *
							rho( g, field_.state.cells[g.first + c.site] );
		const double along = std::max( 0., double( simd_dot( c.velocityMps, into ) ) );
		const double maxJ = ( 2. * workJ ) / ( along + std::sqrt( along * along + 2. * workJ / mass ) );
		const double paid = std::min( impulseNs, maxJ );
		auto footprint = singleSite( g, g, c.supportCm, c.site );
		if ( !( paid > 0. && paid <= 1.e8 && footprint.area > 0. ) )
			return 0.;
		return deposit( g, c.supportCm, 1.f, 0.f, into * float( paid ), 0., false, &footprint ) ? paid : 0.;
	}
	bool roofImpact( uint64_t id, V3 p, V3 impulse, float r, double m3 ) {
		if ( !within( p, 1.e7f ) || !within( impulse, 1.e8f ) ||
			 !( r > 0.f && r <= 2.e5f && m3 > 0 && m3 <= 1.e6 ) )
			return false;
		const Grid* g = observed( id );
		if ( !g || !covers( *g, p ) )
			return false;
		const auto contact = query( *g, p );
		if ( !contact.valid || std::abs( contact.depthCm ) > r )
			return false;
		return deposit( grid_[g - grid_.data()], p, r, 0.f, impulse, m3 );
	}

	double receive( const water::Mouth& m, double offeredM3, uint64_t owner = 0 ) {
		if ( !( offeredM3 > 0. ) || !std::isfinite( offeredM3 ) )
			return 0.;
		const auto target = tail( m );
		if ( !target.valid() )
			return 0.;
		const auto amount = std::min( offeredM3, target.capacityM3 );
		const double accepted = amount > 0. && resolves( m, amount )
									? mobileTransfer( m.reach, m.site, amount, Supply::Culvert, owner )
									: 0.;
		if ( offeredM3 > accepted && registry_.sink ) {
			registry_.sink->rejected( { m.reach, m.site, offeredM3, accepted, offeredM3 - accepted,
										Supply::Culvert, owner,
										amount > accepted ? Refusal::Precision : Refusal::Capacity } );
		}
		return accepted;
	}
	water::Relief outfall( const water::Outfall& link, double dtS, double originZM = 0. ) {
		const auto& a = link.source;
		const auto& b = link.destination;
		if ( a.reach == b.reach && a.site == b.site )
			return {};
		const auto left = upstream( a, originZM ), right = tail( b, originZM );
		const auto flow = water::relief( link.flap, left, right, dtS, std::max( 0.f, -gravity_.z ) );
		if ( !flow )
			return flow;
		if ( !resolves( a, -flow.movedM3 ) || !resolves( b, flow.movedM3 ) )
			return { water::GateState::Unresolved, 0., 0., left.levelM, right.levelM };
		// Both disjoint sites have been checked, and neither callback
		// can observe a half-moved parcel even when an observer throws.
		Exchange debit{}, credit{};
		mobileTransfer( a.reach, a.site, -flow.movedM3, Supply::Outfall, link.flap.id, &debit );
		mobileTransfer( b.reach, b.site, flow.movedM3, Supply::Outfall, link.flap.id, &credit );
		notifyGate( debit );
		notifyGate( credit );
		return water::paid( link.flap, left, right, flow, credit.signedM3, std::max( 0.f, -gravity_.z ) );
	}
	water::Relief outfall( const water::Flap& flap, const water::Mouth& a, water::Reservoir& storage,
						   double dtS, double originZM = 0. ) {
		if ( !storage.id || !std::isfinite( storage.receivedM3 ) || storage.receivedM3 < 0. )
			return {};
		const auto left = upstream( a, originZM ), right = storage.tail;
		const auto flow = water::relief( flap, left, right, dtS, std::max( 0.f, -gravity_.z ) );
		if ( !flow )
			return flow;
		if ( !resolves( a, -flow.movedM3 ) ||
			 storage.tail.capacityM3 - flow.movedM3 == storage.tail.capacityM3 ||
			 storage.receivedM3 + flow.movedM3 == storage.receivedM3 )
			return { water::GateState::Unresolved, 0., 0., left.levelM, right.levelM };
		Exchange debit{};
		mobileTransfer( a.reach, a.site, -flow.movedM3, Supply::Outfall, flap.id, &debit );
		storage.tail.levelM = flow.downstreamM;
		storage.tail.capacityM3 -= flow.movedM3;
		storage.receivedM3 += flow.movedM3;
		notifyGate( debit );
		return water::paid( flap, left, right, flow, -debit.signedM3, std::max( 0.f, -gravity_.z ) );
	}

	// Resolved only on a survey or topology change. Split at grid lines,
	// wall crossings and the projected ends of occluding wet faces.
	// No persistent allocation or per-frame scan belongs to a gate.
	water::SeatResult seat( uint64_t id, V3 pointCm, V2 into, double widthM, double rimM,
							std::span<water::SeatStrip> out, uint64_t owner = 0 ) const {
		const auto* host = observed( id );
		if ( !host || !host->bank || !host->aperture || !within( pointCm, 1.e7f ) ||
			 !covers( *host, pointCm ) || !( widthM > 0. ) || !std::isfinite( widthM ) || !( rimM > 0. ) ||
			 !( rimM <= double( std::numeric_limits<float>::max() ) / 800. ) )
			return {};
		const Grid& g = *host;
		const double z = .01 * ( double( pointCm.z ) - g.box.lowCm.z );
		const double norm = std::hypot( double( into.x ), double( into.y ) );
		if ( z < 0. || z > rimM || !( norm > 0. ) || !std::isfinite( norm ) )
			return {};
		const V2 n = V2{ float( into.x / norm ), float( into.y / norm ) };
		const V2 centre = pointCm.xy - g.box.lowCm.xy;
		const auto& bank = *g.bank;
		double tx = 0., ty = 0., left = 0., right = 0.;
		uint64_t member = 0;
		for ( size_t i = 0; i < bank.lines.size(); ++i ) {
			if ( owner && bank.owners[i] != owner )
				continue;
			const auto [a, b] = bank.lines[i];
			if ( simd_any( centre < simd_min( a, b ) ) || simd_any( centre > simd_max( a, b ) ) ||
				 water::WetBoundary::orient( a, b, centre ) != 0. )
				continue;
			const auto d = b - a;
			const double length = std::hypot( double( d.x ), double( d.y ) );
			if ( !( length > 0. ) || !( n.x * d.y - n.y * d.x > 0.f ) ||
				 std::abs( simd_dot( n, d ) ) > 8. * std::numeric_limits<float>::epsilon() * length )
				continue;
			if ( member && member != bank.owners[i] )
				return {};
			tx = d.x / length;
			ty = d.y / length;
			const auto project = [&]( V2 p ) {
				return tx * ( double( p.x ) - centre.x ) + ty * ( double( p.y ) - centre.y );
			};
			member = bank.owners[i];
			left = std::min( left, project( a ) );
			right = std::max( right, project( b ) );
		}
		if ( !member )
			return {};
		left = std::max( left, -50. * widthM );
		right = std::min( right, 50. * widthM );
		if ( !( left < right ) )
			return {};
		// Geometry lies in centimetres relative to the chart, not to
		// the observer. Never add a large signed global coordinate.
		const auto along = [&]( V2 p ) {
			return tx * ( double( p.x ) - centre.x ) + ty * ( double( p.y ) - centre.y );
		};
		const auto height = [&]( V2 p ) {
			return ty * ( double( p.x ) - centre.x ) - tx * ( double( p.y ) - centre.y );
		};
		const auto lowX = std::max( 0, int( ( centre.x + std::min( tx * left, tx * right ) ) * .01 / g.dx ) );
		const auto lowY = std::max( 0, int( ( centre.y + std::min( ty * left, ty * right ) ) * .01 / g.dy ) );
		const auto highX =
			std::min( g.nx, int( ( centre.x + std::max( tx * left, tx * right ) ) * .01 / g.dx ) + 1 );
		const auto highY =
			std::min( g.ny, int( ( centre.y + std::max( ty * left, ty * right ) ) * .01 / g.dy ) + 1 );
		std::vector<double> cuts{ left, right };
		const auto split = [&]( double v ) {
			if ( v > left && v < right )
				cuts.push_back( v );
		};
		if ( tx != 0. )
			for ( int j = lowX + 1; j < highX; ++j )
				split( ( 100. * j * g.dx - centre.x ) / tx );
		if ( ty != 0. )
			for ( int j = lowY + 1; j < highY; ++j )
				split( ( 100. * j * g.dy - centre.y ) / ty );
		for ( const auto& line : bank.lines ) {
			const double y0 = height( line.a ), y1 = height( line.b );
			if ( y0 == 0. )
				split( along( line.a ) );
			if ( y1 == 0. )
				split( along( line.b ) );
			if ( y0 * y1 < 0. ) {
				const double u = y0 / ( y0 - y1 );
				split( ( 1. - u ) * along( line.a ) + u * along( line.b ) );
			}
		}
		const auto sort = []( auto& events ) {
			std::sort( events.begin(), events.end() );
			events.erase( std::unique( events.begin(), events.end() ), events.end() );
		};
		sort( cuts );
		const auto station = [&]( double t ) {
			return V2{ float( centre.x + t * tx ), float( centre.y + t * ty ) };
		};
		std::vector<double> rays;
		size_t count = 0;
		double total = 0.;
		for ( size_t i = 1; i < cuts.size(); ++i ) {
			const double a = cuts[i - 1], b = cuts[i];
			V2 mid = station( .5 * ( a + b ) );
			for ( int j = 0; j < 2; ++j )
				if ( n[j] != 0.f )
					mid[j] =
						std::nextafter( mid[j], std::copysign( std::numeric_limits<float>::infinity(), n[j] ) );
			const int x = std::clamp( int( .01 * mid.x / g.dx ), 0, g.nx - 1 );
			const int y = std::clamp( int( .01 * mid.y / g.dy ), 0, g.ny - 1 );
			const auto& cell = g.aperture->cells[x + y * g.nx];
			if ( cell.open <= 0.f )
				continue;
			const double distance = height( cell.anchorCm ), anchor = along( cell.anchorCm );
			if ( !( distance > 0. ) )
				continue;
			rays.clear();
			rays.push_back( a );
			rays.push_back( b );
			for ( const auto& line : bank.lines )
				for ( const V2 endpoint : { line.a, line.b } ) {
					const double h = height( endpoint );
					if ( h <= 0. || h >= distance )
						continue;
					const double t = anchor + ( along( endpoint ) - anchor ) * distance / ( distance - h );
					if ( t > a && t < b )
						rays.push_back( t );
				}
			sort( rays );
			for ( size_t j = 1; j < rays.size(); ++j ) {
				const double t = .5 * ( rays[j - 1] + rays[j] );
				const auto p = station( t );
				uint64_t key = member;
				const int site = mouthSite( g, .01 * p.x, .01 * p.y, n, &key );
				if ( site < 0 || site != x + y * g.nx )
					continue;
				const double length = .01 * ( rays[j] - rays[j - 1] );
				if ( !count || out[count - 1].mouth.site != site ) {
					if ( count >= out.size() )
						return {};
					out[count++] = { water::Mouth{ id, site, rimM, .01 * p.x, .01 * p.y, true, n.x, n.y, key },
									 0., .01 * t };
				}
				out[count - 1].widthM += length;
				total += length;
			}
		}
		if ( total > widthM && count ) {
			out[count - 1].widthM -= total - widthM;
			total = widthM;
		}
		return { count, total, widthM - total, true };
	}

private:
	water::Stock stockOf( const Grid& g ) const {
		const auto& p = g.pool;
		const auto& held = p.held;
		water::Stock result;
		const double area = storageM2( g );
		result.areaM2 = area;
		result.authored = p.rimM > 0.;
		const double extra = extraDepthM( g );
		result.spillM = result.authored ? p.rimM : double( g.depth ) + extra;
		result.capacityM3 = area * result.spillM;
		const bool low = held.volume() < .5 * area * g.depth;
		const double value = low ? held.volume() : double( g.depth ) * area + held.departureM3;
		result.liquidM3 = std::max( 0., value );
		result.occupiedM3 = std::max( 0., held.solidM3 );
		const double free =
			( low ? result.capacityM3 - result.liquidM3 : area * extra - held.departureM3 ) - result.occupiedM3;
		result.freeM3 = std::max( 0., free );
		result.excessM3 = std::max( 0., -free );
		result.rainM3 = g.rainM3;
		result.runoffM3 = result.rejectedM3 = g.runoffM3;
		result.rejectedRainM3 = p.rejectedRainM3;
		result.rejectedArrivalM3 = p.rejectedArrivalM3;
		result.spilledM3 = p.spilledM3;
		result.withdrawnM3 = p.withdrawnM3;
		return result;
	}
	double drawMouth( const water::Mouth& m, double approved, double invert, uint64_t owner, Supply kind ) {
		if ( !( approved > 0. ) || !std::isfinite( approved ) || !( invert >= 0. ) || !std::isfinite( invert ) )
			return 0.;
		const auto t = upstream( m );
		const Grid* g = observed( m.reach );
		if ( !g || !t.valid() || t.capacityM3 <= 0. )
			return 0.;
		const Cell& c = field_.state.cells[g->first + m.site];
		const double local = std::max( 0., mobileM( *g, c ) + double( c.solid ) - invert ) * t.areaM2;
		const double amount = std::min( { approved, local, t.capacityM3 } );
		if ( !resolves( m, -amount ) )
			return 0.;
		return -mobileTransfer( m.reach, m.site, -amount, kind, owner );
	}

public:
	// Rebind after a stream or survey change. Only resident reaches
	// accept a surveyed spill. A failed update preserves the old map.
	bool setRims( std::span<const water::Rim> rims ) {
		if ( rims.size() > size_t( size_ ) )
			return false;
		std::array<double, maxBoxes> applied{};
		for ( const auto& r : rims ) {
			const auto* g = observed( r.reach );
			if ( !g || !( r.spillM > 0. ) || !std::isfinite( r.spillM ) ||
				 !std::isfinite( storageM2( *g ) * r.spillM ) )
				return false;
			auto& slot = applied[g - grid_.data()];
			if ( slot > 0. )
				return false;
			slot = r.spillM;
		}
		for ( int i = 0; i < size_; ++i )
			grid_[i].pool.rimM = applied[i];
		return true;
	}
	water::Stock stock( uint64_t id ) const {
		const auto* g = observed( id );
		return g ? stockOf( *g ) : water::Stock{};
	}
	// The lateral receiver approves first. A positive return is a debit
	// from this reach. The signed exchange and volume retain their owner.
	double spill( const water::Mouth& m, double approvedM3, uint64_t owner = 0 ) {
		const auto state = stock( m.reach );
		if ( !( approvedM3 > 0. ) || !std::isfinite( approvedM3 ) || !state.authored )
			return 0.;
		// A transient wave can cross this opening before the average
		// stage reaches its crest. Only this wet donor can pay.
		return drawMouth( m, approvedM3, state.spillM, owner, Supply::Spill );
	}
	double withdraw( const water::Mouth& m, double approvedM3, double invertM = 0., uint64_t owner = 0 ) {
		return drawMouth( m, approvedM3, invertM, owner, Supply::Withdrawal );
	}

	// Lateral stores carry an independently paid parcel across a
	// surveyed channel face. This is local transport, never rain,
	// phase change or another payment of the culvert flow.
	// Emit the *open parts* of an external hydraulic half-face, in
	// centimetres from the survey's run origin. The regular wave solve
	// closes an exterior boundary even when no wall occupies it. Reuse
	// its geometric visibility and wet windows before that closure.
	template <class Fn>
	void benchOpening( uint64_t id, int site, int axis, int side, double originCm, double nominalLowCm,
					   double nominalHighCm, water::HydraulicPage::Scratch& scratch, Fn emit ) const {
		const Grid* g = observed( id );
		if ( !g || site < 0 || site >= g->count() || axis < 0 || axis > 1 || ( side != -1 && side != 1 ) )
			return;
		const int x = site % g->nx, y = site / g->nx;
		if ( ( axis == 0 ? x : y ) != ( side < 0 ? 0 : ( axis == 0 ? g->nx : g->ny ) - 1 ) )
			return;
		if ( field_.state.cells[g->first + site].open <= 0.f )
			return;
		if ( !g->bank || !g->aperture ) {
			emit( nominalLowCm, nominalHighCm );
			return;
		}
		const auto half = g->aperture->side( g->bank.get(), x, y, axis, side > 0 ? 1 : 0 );
		auto& pieces = scratch.breaks;
		pieces = { 0., 1. };
		half.project( scratch.edges, pieces );
		water::HydraulicPage::Scratch::sorted( pieces );
		const double a = originCm + half.a[1 - axis], b = originCm + half.b[1 - axis];
		if ( !( b > a ) )
			return;
		// Group touching clear intervals. A blocked band, even narrow,
		// receives neither an overlap share nor a through-crest drive.
		double start = -1.;
		for ( size_t i = 1; i < pieces.size(); ++i ) {
			const double l = pieces[i - 1], u = pieces[i];
			if ( !( u > l ) )
				continue;
			if ( half.cover( .5 * ( l + u ), scratch.edges ) == water::HydraulicPage::none ) {
				if ( start < 0. )
					start = l;
			} else if ( start >= 0. ) {
				emit( std::lerp( a, b, start ), std::lerp( a, b, l ) );
				start = -1.;
			}
		}
		if ( start >= 0. )
			emit( std::lerp( a, b, start ), b );
	}

	struct BenchSection {
		double areaM2{}, mobileM3{}, stageM{};
	};
	bool benchActive( uint64_t id ) const {
		const auto* g = observed( id );
		return g && ( g->active || g->dynamic );
	}
	// A deferred level shift can change the opening even when the
	// carrier solved no waves. Read either edge once in local order.
	bool benchActive( uint64_t id, double lastUniformM ) const {
		const auto* g = observed( id );
		return g && ( g->active || g->dynamic || g->uniformM != lastUniformM );
	}
	double benchLevels( uint64_t id, bool alongX, std::span<float> out ) const {
		const auto* g = observed( id );
		if ( !g || out.size() != size_t( 2 * ( alongX ? g->nx : g->ny ) ) )
			throw std::logic_error( "Bench support changed without a resident survey" );
		const auto* cells = field_.state.cells.data() + g->first;
		const int count = alongX ? g->nx : g->ny;
		const int stride = alongX ? 1 : g->nx;
		const int positive = alongX ? ( g->ny - 1 ) * g->nx : g->nx - 1;
		const auto level = [&]( const Cell& c ) {
			const double depth = mobileM( *g, c );
			return depth > 0. && c.open > 0.f ? float( depth + c.solid ) : 0.f;
		};
		for ( int i = 0; i < count; ++i ) {
			out[i] = level( cells[i * stride] );
			out[i + count] = level( cells[i * stride + positive] );
		}
		return g->uniformM;
	}
	BenchSection benchSection( uint64_t id, int site ) const {
		const auto* g = observed( id );
		if ( !g || site < 0 || site >= g->count() )
			return {};
		const auto& c = field_.state.cells[g->first + site];
		const double area = openAreaM2( *g, c );
		const double mobile = mobileM( *g, c );
		return { area, mobile * area, mobile > 0. ? mobile + c.solid : 0. };
	}
	double benchTransfer( uint64_t id, int site, double signedM3 ) {
		water::Mouth m{};
		m.reach = id;
		m.site = site;
		if ( !resolves( m, signedM3 ) )
			return 0.;
		return mobileTransfer( id, site, signedM3, Supply::Bench, id );
	}
	// Changes only the mobile amount. The thermal owner supplies the
	// signed change in liquid volume after its phase/energy solve. Split
	// before or after step(), never while the face callbacks are reading
	// a frozen donor set. The receipt carries momentum at local velocity.
	// Publish the already equilibrated state of one wet column.
	// No receipt can create material or change its placement here.
	void equilibrated( uint64_t id, int site, const liquids::Properties& props, double salt ) {
		auto* g = reach( id );
		if ( !g || site < 0 || site >= g->count() || !g->liquidState.profile )
			throw std::domain_error( "Liquid state has no owning column" );
		auto& c = field_.state.cells[g->first + site];
		if ( !( c.open > 0. ) )
			throw std::domain_error( "Liquid state inside a solid" );
		LocalLiquid local{};
		if ( mobileM( *g, c ) > 0. ) {
			if ( !( props.densityKgM3 > 0. && props.kelvin > 0. && props.viscosityPaS > 0. &&
					props.bulkPa > 0. && props.tensionNm > 0. && salt >= 0. && salt <= 42. &&
					std::isfinite( props.densityKgM3 + props.kelvin + props.viscosityPaS + props.tensionNm +
								   props.bulkPa ) &&
					props.pressurePa == g->liquidState.surface.pressurePa ) )
				throw std::domain_error( "Incomplete equilibrated column" );
			const auto& initial = g->liquidState.surface;
			if ( props.kelvin != initial.kelvin || props.densityKgM3 != initial.densityKgM3 ||
				 float( salt ) != g->liquidState.profile->data.salinityGkg ) {
				local = { props.densityKgM3,		props.kelvin,  float( props.viscosityPaS ),
						  float( props.tensionNm ), float( salt ), float( props.bulkPa ) };
			}
		}
		if ( local == c.local )
			return;
		c.local = local;
		activate( *g );
		++revision_;
	}
	double phaseTransfer( uint64_t id, int site, double signedM3 ) {
		return mobileTransfer( id, site, signedM3, Supply::Phase, 0 );
	}

private:
	double mobileTransfer( uint64_t id, int site, double signedM3, Supply kind, uint64_t owner,
						   Exchange* defer = nullptr ) {
		if ( signedM3 == 0. || !std::isfinite( signedM3 ) )
			return 0.;
		Grid* host = reach( id );
		if ( !host || site < 0 || site >= host->count() )
			return 0.;
		Grid& g = *host;
		Cell& c = field_.state.cells[g.first + site];
		if ( c.open <= 0.f )
			return 0.;
		const double area = openAreaM2( g, c );
		const double old = mobileM( g, c ), available = old * area;
		const double accepted = std::max( signedM3, -available );
		if ( accepted == 0. )
			return 0.;
		// Full drying bypasses the safety reserve used for externally
		// emitted spray. In particular (h*A)/A need not round back to h.
		const bool empty = accepted == -available;
		const double change = accepted / area;
		const double next = empty ? 0. : ( accepted < 0. ? ( available + accepted ) / area : old + change );
		if ( !( next <= double( std::numeric_limits<float>::max() ) / 400. ) )
			return 0.;
		activate( g );
		if ( g.uniformM != 0. )
			expandUniform( g );

		const bool had = g.hasLiquid, wasWet = c.hadLiquid;
		g.pool.held.add( accepted );
		if ( empty )
			g.pool.held.solidM3 -= double( c.solid ) * area;
		g.bays.add( site, accepted, empty ? double( c.solid ) * area : 0. );
		// Keep tiny positive refills about the bed. At normal levels,
		// storing around the rest datum preserves incremental mass too.
		if ( next < .5 * double( g.depth ) ) {
			c.rise = float( next - g.depth );
			c.exchange = next - ( double( g.depth ) + c.rise );
		} else {
			const double lift = ( double( c.rise ) + c.exchange ) + change;
			c.rise = float( lift );
			c.exchange = lift - c.rise;
		}
		if ( kind == Supply::Phase || accepted < 0. ) {
			if ( c.supplyM > 0.f && old > 0. )
				c.supplyM = float( next * std::min( double( c.supplyM ) / old, 1. ) );
			if ( kind != Supply::Phase )
				c.removedM += float( -change );
		} else
			c.supplyM += float( change );
		c.hadLiquid = !empty;
		if ( empty )
			c.local = {};
		g.wetSites += int( c.hadLiquid ) - int( old > 0. );
		g.hasLiquid = g.wetSites > 0;

		if ( !g.hasLiquid ) {
			g.pool.held = { 0., -double( g.depth ) * storageM2( g ), 0. };
			for ( auto& bay : g.bays.open )
				bay.held = { 0., -double( g.depth ) * bay.areaM2, 0. };
		}
		if ( g.currentBase >= 0 )
			portLimit( g, c, accepted );
		const int x = site % g.nx, y = site / g.nx;
		if ( empty ) {
			c.foam = c.solid = c.target = c.followingM = c.supplyM = c.removedM = 0.f;
			// Keep inward motion of wet neighbours. A dry donor can no
			// longer carry outward velocity, kick or viscous history.
			const auto clear = []( float& v, float& kick, water::ViscousColumn& modes, float sign ) {
				if ( sign * v >= 0.f ) {
					v = 0.f;
					modes = {};
				}
				if ( sign * kick > 0.f )
					kick = 0.f;
			};
			clear( c.vx, c.kickX, c.crossX, 1.f );
			clear( c.vy, c.kickY, c.crossY, 1.f );
			const int a = x ? g.first + site - 1 : west( g, y ), b = y ? g.first + site - g.nx : south( g, x );
			if ( a >= 0 ) {
				Cell& w = field_.state.cells[a];
				if ( x == 0 && ( w.vx < 0 || w.kickX < 0 || simd_any( w.crossX.fast != 0.f ) ) )
					activate( grid_[g.left] );
				clear( w.vx, w.kickX, w.crossX, -1.f );
			}
			if ( b >= 0 ) {
				Cell& s = field_.state.cells[b];
				if ( y == 0 && ( s.vy < 0 || s.kickY < 0 || simd_any( s.crossY.fast != 0.f ) ) )
					activate( grid_[g.bottom] );
				clear( s.vy, s.kickY, s.crossY, -1.f );
			}
			c.fast = false;
		}
		const float h = c.head();
		if ( h < 0.f ) {
			g.depressed = true;
			depressed_ |= bit( g );
		}
		g.peakCm = std::max( g.peakCm, 100.f * std::abs( h ) );
		if ( wasWet != c.hadLiquid || std::abs( h - c.wakeHead ) >= .0005f ) {
			const float dx = g.dx * 100.f, dy = g.dy * 100.f;
			const float px = g.box.lowCm.x + x * dx, py = g.box.lowCm.y + y * dy, z = g.box.highCm.z;
			wake( id,
				  rigid::Bounds{ V3{ px - dx, py - dy, z + 100.f * std::min( h, c.wakeHead ) - rigid::skinCm },
								 V3{ px + 2.f * dx, py + 2.f * dy,
									 z + 100.f * std::max( h, c.wakeHead ) + rigid::skinCm } } );
			c.wakeHead = h;
		}
		if ( had != g.hasLiquid )
			prepareTraction();
		if ( kind == Supply::Phase ) {
			const double increment = accepted - g.phaseError;
			const double total = g.phaseM3 + increment;
			g.phaseError = ( total - g.phaseM3 ) - increment;
			g.phaseM3 = total;
		} else if ( kind == Supply::Culvert )
			g.culvertM3 += accepted;
		else if ( kind == Supply::Bench )
			g.benchM3 += accepted;
		else if ( kind == Supply::Spill )
			g.pool.spilledM3 -= accepted;
		else if ( kind == Supply::Withdrawal )
			g.pool.withdrawnM3 -= accepted;
		else if ( accepted < 0. )
			g.outfallSentM3 -= accepted;
		else
			g.outfallReceivedM3 += accepted;
		++revision_;
		const Exchange event{ id, site, change, accepted, kind == Supply::Phase || accepted < 0., kind, owner };
		if ( defer )
			*defer = event;
		else
			notifyGate( event );
		return accepted;
	}

public:
	void step( V3 gravityMps2 ) {
		step( gravityMps2, []( int count, auto fn ) {
			for ( int i = 0; i < count; ++i )
				fn( i );
		} );
	}
	// Both stages must join before run returns. The caller controls grain
	// and scheduling. Only the serial seam pass can update two grids.
	template <class Batch> void step( V3 gravityMps2, Batch&& run ) {
		step( gravityMps2, std::forward<Batch>( run ), nullptr );
	}
	template <class Batch, class Flux> void step( V3 gravityMps2, Batch&& run, Flux&& sink ) {
		step( gravityMps2, std::forward<Batch>( run ), std::forward<Flux>( sink ), nullptr );
	}
	template <class Batch, class Flux, class Wall>
	void step( V3 gravityMps2, Batch&& run, Flux&& sink, Wall&& walls ) {
		step( gravityMps2, std::forward<Batch>( run ), std::forward<Flux>( sink ), std::forward<Wall>( walls ),
			  nullptr );
	}
	template <class Batch, class Flux, class Wall, class Current>
	void step( V3 gravityMps2, Batch&& run, Flux&& sink, Wall&& walls, Current&& flow ) {
		constexpr bool projected = !std::is_same_v<std::remove_cvref_t<Current>, std::nullptr_t>;
		constexpr bool observer = !std::is_same_v<std::remove_cvref_t<Flux>, std::nullptr_t>;
		constexpr bool wallsEnabled = !std::is_same_v<std::remove_cvref_t<Wall>, std::nullptr_t>;
		[[maybe_unused]] std::conditional_t<observer || wallsEnabled || projected, std::exception_ptr,
											std::nullptr_t> failed{};
		if ( !within( gravityMps2, 1.e4f ) )
			return;
		if ( !needsStep( gravityMps2 ) ) {
			if constexpr ( projected )
				visitThroughflow( flow );
			return;
		}
		refundPending();
		if ( simd_any( gravity_ != gravityMps2 ) ) {
			const bool lateral = gravity_.x != 0 || gravity_.y != 0 || gravityMps2.x != 0 || gravityMps2.y != 0;
			for ( int i = 0; i < size_; ++i ) {
				if ( lateral || grid_[i].idleDigest )
					activate( grid_[i] );
			}
			for ( int i = 0; i < restCount_; ++i ) {
				const AtRest& r = rests_[i];
				wake( grid_[r.reach].box.id, { r.p - r.radius, r.p + r.radius } );
			}
			gravity_ = gravityMps2;
			if ( tide_.network )
				loadTide();
			updateForcing();
			rainBands();
		}
		// Include wind in the frozen pressure donor set before a
		// uniform rain rise or a sleeping support is reintroduced.
		visit( traction_, [&]( Grid& g ) { activate( g ); } );
		const bool hadRain = rainfall_.visible != 0;
		advanceRain();
		// Refund and incident rain have now reached their actual donors.
		// No subsequent surface-only update alters mobile stock before
		// the joined face receipts. Both observers see the same amount.
		if ( tide_.reopen )
			loadTide();
		if constexpr ( projected ) {
			try {
				visitThroughflow( flow );
			} catch ( ... ) {
				failed = std::current_exception();
			}
		}
		if ( active() || forcing_ || hadRain || ( bankWords_ && rainfall_.receiving() ) ) {
			++revision_;
			advanceWind<false>( gravityMps2 );
			visit( detail_, [&]( Grid& g ) { propagate( g, std::max( 0.f, -gravityMps2.z ) ); } );
			if ( active_ ) {
				for ( int i = 0; i < restCount_; ++i ) {
					AtRest& r = rests_[i];
					Grid& g = grid_[r.reach];
					if ( !r.deferred && ( active_ & ( bit( r.reach ) | g.neighbours ) ) )
						deposit( g, r.p, r.radius, r.volume, {}, 0, true );
					r.deferred = false;
				}
				// Freeze the donor set for this solve. Newly reached grids
				// receive edge flux now and solve interiors on the next step,
				// independently of grid IDs or channel direction.
				uint64_t donors = active_, touched = active_;
				visit( active_, [&]( Grid& g ) { donors |= g.inlets; } );
				if constexpr ( wallsEnabled ) {
					try {
						visitWalls( donors, walls );
					} catch ( ... ) {
						if ( !failed )
							failed = std::current_exception();
					}
				}
				batch( active_, run, [&]( Grid& g ) { advance<true>( g, gravityMps2 ); } );
				visit( donors, [&]( Grid& g ) { touched |= advance<false>( g, gravityMps2 ); } );
				if constexpr ( observer ) {
					try {
						visitFlux( touched, sink );
					} catch ( ... ) {
						if ( !failed )
							failed = std::current_exception();
					}
				}
				Changed feedback[maxBoxes]{};
				batch( touched, run, [&]( Grid& g ) { feedback[&g - grid_.data()] = finish( g ); } );
				active_ = 0;
				depressed_ &= ~touched;
				bool phaseEdge = false;
				visit( touched, [&]( Grid& g ) {
					const Changed& event = feedback[&g - grid_.data()];
					if ( event.id )
						wake( event.id, event.area );
					phaseEdge |= event.phaseEdge;
					if ( g.depressed )
						depressed_ |= bit( g );
					if ( g.active )
						active_ |= bit( g );
				} );
				if ( phaseEdge )
					prepareTraction();
				if ( tide_.network && ( touched & tide_.network->charts ) )
					loadTide();
			}
		}
		appliedCount_ = 0;
		lastCount_ = thisCount_;
		thisCount_ = 0;
		std::copy_n( current_.begin(), lastCount_, previous_.begin() );
		if constexpr ( observer || wallsEnabled || projected ) {
			if ( failed )
				std::rethrow_exception( failed );
		}
	}

private:
	struct VisiblePacket {
		const Packet* packet{};
		V2 centreCm{};
	};
	struct Visible {
		unsigned index{}, count{};
		std::array<VisiblePacket, maxPackets> waves{};
	};
	static bool sweptCentre( V2 origin, V2 end, V2 size ) {
		float low = 0.f, high = 1.f;
		for ( int axis = 0; axis < 2; ++axis ) {
			const float v = end[axis] - origin[axis];
			if ( v == 0.f ) {
				if ( origin[axis] < 0.f || origin[axis] > size[axis] )
					return false;
				continue;
			}
			const float a = -origin[axis] / v, b = ( size[axis] - origin[axis] ) / v;
			low = std::max( low, std::min( a, b ) );
			high = std::min( high, std::max( a, b ) );
		}
		return low <= high;
	}
	uint64_t packetSpan( int source, const Packet& w ) const {
		const Grid& owner = grid_[source];
		const float width = 1.f / ( water::radialWidth * w.kPerCm );
		const float outer = w.radiusCm + width, inner = w.radiusCm - width;
		uint64_t pending = bit( source ), visited = 0, mask = 0;
		while ( pending ) {
			const int next = std::countr_zero( pending );
			pending &= pending - 1;
			visited |= bit( next );
			const Grid& g = grid_[next];
			const V2 extent = g.box.highCm.xy - g.box.lowCm.xy;
			const V2 offset = owner.box.lowCm.xy - g.box.lowCm.xy;
			const V2 centre = w.centreCm + offset;
			const V2 near = centre - simd_clamp( centre, V2{}, extent );
			// Reachable through the connected disc, including a dry
			// phase in its centre. A strong current may already have
			// carried the whole packet beyond an intermediate reach.
			if ( simd_length_squared( near ) <= outer * outer ) {
				if ( inner <= 0 || simd_length_squared( simd_max(
									   simd_abs( centre ), simd_abs( extent - centre ) ) ) >= inner * inner )
					mask |= bit( next );
			} else if ( !sweptCentre( w.launchCm + offset, centre, extent ) )
				continue;
			pending |= g.neighbours & ~visited;
		}
		return mask;
	}
	// The source clock belongs to the emitting reach. If two reaches
	// compete for capacity, accept a packet everywhere or nowhere.
	// Uncontested publication keeps the established source/slot order.
	void visiblePackets( std::array<Visible, maxBoxes>& output ) const {
		struct Request {
			uint64_t targets;
			unsigned source;
			float rank;
		};
		std::array<Request, maxBoxes * maxPackets> requests;
		std::array<uint16_t, maxBoxes> counts{};
		unsigned total = 0;
		uint64_t crowded = 0;
		for ( uint64_t m = detail_; m; m &= m - 1 ) {
			const unsigned i = std::countr_zero( m );
			const auto& n = grid_[i];
			for ( unsigned j = 0; j < maxPackets; ++j ) {
				const Packet& w = n.packets[j];
				if ( !( w.amplitudeCm > 0 ) )
					continue;
				const uint64_t mask = packetSpan( i, w );
				if ( !mask )
					continue;
				for ( uint64_t q = mask; q; q &= q - 1 ) {
					const unsigned t = std::countr_zero( q );
					if ( ++counts[t] > maxPackets )
						crowded |= bit( t );
				}
				requests[total++] = { mask, i * maxPackets + j, 0.f };
			}
		}
		if ( crowded ) {
			std::array<unsigned, maxBoxes * maxPackets> order;
			unsigned n = 0;
			for ( unsigned i = 0; i < total; ++i ) {
				auto& item = requests[i];
				if ( !( item.targets & crowded ) )
					continue;
				const Grid& g = grid_[item.source / maxPackets];
				item.rank = pressureRank( g, g.packets[item.source % maxPackets] );
				order[n++] = i;
			}
			std::sort( order.begin(), order.begin() + n, [&]( unsigned a, unsigned b ) {
				const auto& l = requests[a];
				const auto& r = requests[b];
				return l.rank == r.rank ? l.source < r.source : l.rank > r.rank;
			} );
			counts.fill( 0 );
			uint64_t full = 0;
			for ( unsigned i = 0; i < n; ++i ) {
				auto& item = requests[order[i]];
				if ( item.targets & full ) {
					item.targets = 0;
					continue;
				}
				for ( uint64_t m = item.targets & crowded; m; m &= m - 1 ) {
					const unsigned t = std::countr_zero( m );
					if ( ++counts[t] == maxPackets )
						full |= bit( t );
				}
			}
		}
		for ( unsigned i = 0; i < total; ++i ) {
			const auto& item = requests[i];
			const auto& g = grid_[item.source / maxPackets];
			const auto& w = g.packets[item.source % maxPackets];
			for ( uint64_t m = item.targets; m; m &= m - 1 ) {
				const unsigned t = std::countr_zero( m );
				auto& dst = output[t];
				const V2 delta = g.box.lowCm.xy - grid_[t].box.lowCm.xy;
				dst.waves[dst.count++] = { &w, w.centreCm + delta };
			}
		}
	}

public:
	// xyz in words at render origin. No simulation state is consumed
	// by packing or drawing. A short destination fails without writes.
	size_t pack( std::span<V4> dst, V3 renderOffsetCm, WaterHistory* history = nullptr,
				 bool cut = false ) const {
		if ( dst.empty() || !within( renderOffsetCm, 1.e7f ) )
			return 0;
		if ( !active() && !bankWords_ && !depressed_ ) {
			if ( history )
				history->count_ = 0;
			dst[0] = {};
			return 1;
		}
		int count = 0;
		size_t gravitySize = 0;
		size_t need = 1 + ( rainfall_.visible ? 1 + water::rainHistoryWords : 0 );
		static_assert( maxBoxes == 64 && sizeof( V4 ) == 16 );
		std::array<Visible, maxBoxes> visible{};
		if ( detail_ )
			visiblePackets( visible );
		for ( int i = 0; i < size_; ++i ) {
			const Grid& g = grid_[i];

			if ( !drawGrid( g ) && !visible[i].count && !g.wind.modes && !g.gravity.modes && !g.rain.variance &&
				 !g.bank )
				continue;
			visible[i].index = count++;
			gravitySize += gravityWords( g );
			need += 3 + 2 * visible[i].count + ( drawGrid( g ) ? g.count() : 0 );
			if ( rainfall_.visible ) {
				need += water::rainWords;
				if ( g.rain.variance > 0 && g.partial( rainfall_.clock ) )
					need += ( g.count() + 3 ) / 4;
			}
			if ( swell_ )
				++need;
			if ( g.wind.modes )
				need += 1 + g.wind.modes + ( g.wind.modes + 1 ) / 2 + ( g.nodes() + 3 ) / 4;
		}
		if ( gravitySize || bankWords_ )
			++need;
		if ( gravitySize )
			need += gravitySize + size_t( count );
		if ( bankWords_ ) {
			need += bankWords_ + 2 * size_t( count );
			for ( int i = 0; i < size_; ++i ) {
				const auto& g = grid_[i];
				if ( g.aperture && drawGrid( g ) )
					need += g.aperture->stencil.size();
			}
		}
		if ( dst.size() < need )
			return 0;
		static_assert( maxBoxes == WaterHistory::capacity );
		std::array<WaterHistory::Entry, maxBoxes> frames;
		int used = 0;
		const size_t directory = 1 + 3 * count;
		const size_t rainDirectory = rainfall_.visible ? directory + ( swell_ ? count : 0 ) : 0;
		const size_t clock = rainDirectory ? rainDirectory + water::rainWords * count : 0;
		dst[0] =
			V4{ float( count ), swell_ ? float( directory ) : 0.f, float( rainDirectory ), float( clock ) };
		size_t head = 1,
			   cursor = clock ? clock + 1 + water::rainHistoryWords : directory + ( swell_ ? count : 0 );
		if ( clock ) {
			const uint64_t ticks = rainfall_.clock;
			dst[clock] = V4{ float( ticks % water::rainIntervals ),
							 float( ( ticks / water::rainIntervals ) & 0xffffffu ),
							 float( water::rainIntervals ), water::rainSeconds };
			for ( unsigned j = 0; j < water::rainHistoryWords; ++j ) {
				V4 rates{};
				for ( unsigned lane = 0; lane < 4 && 4 * j + lane < water::rainIntervals; ++lane )
					rates[lane] = rainfall_.recent[4 * j + lane];
				dst[clock + 1 + j] = rates;
			}
		}
		for ( int i = 0; i < size_; ++i ) {
			const Grid& g = grid_[i];
			if ( !drawGrid( g ) && !visible[i].count && !g.wind.modes && !g.gravity.modes && !g.rain.variance &&
				 !g.bank )
				continue;
			const V3 lo = g.box.lowCm + renderOffsetCm;
			dst[head++] =
				V4{ lo.x, lo.y, g.box.highCm.z + renderOffsetCm.z, drawGrid( g ) ? float( cursor ) : 0.f };
			dst[head++] = V4{ .01f / g.dx, .01f / g.dy, float( g.nx ), float( g.ny ) };
			const size_t detail = head++;
			if ( drawGrid( g ) ) {
				for ( int y = 0; y < g.ny; ++y ) {
					const Cell* row = &field_.state.cells[g.first + y * g.nx];
					for ( int x = 0; x < g.nx; ++x ) {
						const Cell* c = row + x;
						const float h = c->head();
						const float left = x ? c[-1].head() : h;
						const float right = x + 1 < g.nx ? c[1].head() : h;
						const float bottom = y ? c[-g.nx].head() : h;
						const float top = y + 1 < g.ny ? c[g.nx].head() : h;
						float sx = ( right - left ) * ( .5f / g.dx ), sy = ( top - bottom ) * ( .5f / g.dy );
						// Both sides of an outlet use the same secant.
						if ( x == 0 && g.left >= 0 )
							sx = 2.f * ( h - field_.state.cells[west( g, y )].head() ) /
								 ( g.dx + grid_[g.left].dx );
						if ( x == g.nx - 1 && g.right >= 0 ) {
							const Grid& n = grid_[g.right];
							sx = 2.f * ( field_.state.cells[n.first + y * n.nx].head() - h ) / ( g.dx + n.dx );
						}
						if ( y == 0 && g.bottom >= 0 )
							sy = 2.f * ( h - field_.state.cells[south( g, x )].head() ) /
								 ( g.dy + grid_[g.bottom].dy );
						if ( y == g.ny - 1 && g.top >= 0 ) {
							const Grid& n = grid_[g.top];
							sy = 2.f * ( field_.state.cells[n.first + x].head() - h ) / ( g.dy + n.dy );
						}
						if ( g.aperture && g.aperture->cuts ) {
							const int j = y * g.nx + x;
							const auto wet = [&]( int link, int face, bool north ) {
								if ( link < 0 )
									return 0.f;
								const auto& n = grid_[link];
								return gateAt( n, face - n.first, north ).open;
							};
							const float a =
								x ? gateAt( g, j - 1, false ).open : wet( g.left, west( g, y ), false );
							const float b = gateAt( g, j, false ).open;
							const float d =
								y ? gateAt( g, j - g.nx, true ).open : wet( g.bottom, south( g, x ), true );
							const float e = gateAt( g, j, true ).open;
							if ( !( c->open > 0 ) )
								sx = sy = 0;
							else {
								if ( x + 1 == g.nx && g.right >= 0 )
									sx *= b;
								else if ( x == 0 && g.left >= 0 )
									sx *= a;
								else
									sx = ( ( right - h ) * b + ( h - left ) * a ) * ( .5f / g.dx );
								if ( y + 1 == g.ny && g.top >= 0 )
									sy *= e;
								else if ( y == 0 && g.bottom >= 0 )
									sy *= d;
								else
									sy = ( ( top - h ) * e + ( h - bottom ) * d ) * ( .5f / g.dy );
							}
						}

						dst[cursor++] = V4{ sx, sy, 100.f * ( h + float( g.uniformM ) ), c->foam };
					}
				}
			}
			// Four six-bit descriptor indexes occupy one exactly representable
			// 24-bit integer in a float. Self means a closed or dormant neighbour.
			const auto side = [&]( int link ) {
				return link >= 0 && ( drawGrid( grid_[link] ) || grid_[link].rain.variance > 0 )
						   ? visible[link].index
						   : visible[i].index;
			};
			const unsigned neighbours = side( g.left ) | ( side( g.right ) << 6 ) | ( side( g.bottom ) << 12 ) |
										( side( g.top ) << 18 );
			dst[detail] =
				V4{ float( visible[i].count ), float( cursor ), 100.f * g.depth, float( neighbours ) };
			for ( unsigned j = 0; j < visible[i].count; ++j ) {
				const VisiblePacket& item = visible[i].waves[j];
				const Packet& w = *item.packet;
				dst[cursor++] = V4{ item.centreCm.x, item.centreCm.y, w.radiusCm, w.amplitudeCm };
				dst[cursor++] = V4{ w.kPerCm, w.phase, 0, 0 };
			}
			const auto* old = history && !cut ? history->find( g.box.id ) : nullptr;
			WaterHistory::Entry* next = nullptr;
			if ( history && ( g.wind.modes || g.gravity.modes || g.rain.variance > 0 ) ) {
				next = &frames[used++];
				*next = {};
				next->id = g.box.id;
			}
			if ( rainDirectory ) {
				const size_t at = rainDirectory + water::rainWords * visible[i].index;
				const auto& s = g.rain;
				if ( s.variance > 0 ) {
					size_t cover = 0;
					if ( g.partial( rainfall_.clock ) ) {
						cover = cursor;
						for ( int j = 0; j < g.count(); j += 4 ) {
							V4 encoded{};
							for ( int a = 0; a < 4 && j + a < g.count(); ++a ) {
								const int cell = g.first + j + a;
								const auto until = field_.state.cover[cell] >> 16;
								const auto window = until > rainfall_.clock
														? 1 + water::rainIntervals - ( until - rainfall_.clock )
														: 0;
								encoded[a] = float( ( window << 16 ) | field_.state.cells[cell].sky );
							}
							dst[cursor++] = encoded;
						}
					}
					const auto& b = s.band;
					float gain = 1;
					if ( old && old->rainTick && rainfall_.clock >= old->rainTick ) {
						const auto delta = rainfall_.clock - old->rainTick;
						gain = delta ? WaterHistory::gain( double( delta ) * SimulationTick * b.omega )
									 : old->rainGain;
					}
					if ( next ) {
						next->rainTick = rainfall_.clock;
						next->rainGain = gain;
					}
					const double x = ( originXcm_ + g.box.lowCm.x ) / b.pitchCm;
					const double y = ( originYcm_ + g.box.lowCm.y ) / b.pitchCm;
					dst[at] = V4{ float( std::floor( x ) ), float( std::floor( y ) ),
								  float( x - std::floor( x ) ), float( y - std::floor( y ) ) };
					dst[at + 1] = V4{ b.pitchCm, .01f * b.k, b.omega, b.speedCmS };
					const float amplitudeGain = gain * s.gain();
					dst[at + 2] =
						V4{ b.amplitude * amplitudeGain, b.maxCm * amplitudeGain, b.damping, b.widthCm };
					dst[at + 3] = V4{ float( cover * 128 + s.elapsed ), s.variance, s.selected() * gain * gain,
									  b.chancePerFlux };
				} else {
					for ( unsigned j = 0; j < water::rainWords; ++j )
						dst[at + j] = {};
				}
			}
			if ( !swell_ )
				continue;
			V4& wind = dst[directory + visible[i].index];
			wind = {};
			if ( !g.wind.modes )
				continue;

			const size_t mask = cursor;
			const auto incident = incidentSignal( g );
			water::IncidentPage attenuation;
			for ( int j = 0; j < g.nodes(); j += 4 ) {
				V4 encoded{};
				for ( int a = 0; a < 4 && j + a < g.nodes(); ++a ) {
					const auto address = g.nodeFirst() + j + a;
					const uint32_t direct = field_.state.exposure[address];
					const uint32_t data = ( direct & blockedNode )
											  ? attenuation.code( incident, field_.state.gravityFetch[address] )
											  : direct;
					encoded[a] = float( data & packedNode );
				}
				dst[cursor++] = encoded;
			}
			cursor += ( g.wind.modes + 1 ) / 2;
			dst[cursor++] = g.wind.cardinal / 63.f;
			const auto firstMode = cursor;
			wind = V4{ float( cursor ), float( g.wind.modes ), float( mask ), g.wind.total };
			if ( next ) {
				next->windStart = g.wind.started;
				next->phase = g.wind.shutter;
			}
			for ( int j = 0; j < water::windModes; ++j ) {
				float gain = 1;
				if ( old && old->windStart == g.wind.started ) {
					const double delta = g.wind.shutter[j] - old->phase[j];
					gain = delta == 0 ? old->gain[j] : WaterHistory::gain( delta );
				}
				if ( next )
					next->gain[j] = gain;
				if ( !g.wind.variance[j] )
					continue;
				const auto n = cursor - firstMode;
				auto& origin = dst[firstMode - 2 - n / 2];
				if ( n & 1u )
					origin.zw = anchor( g, j );
				else
					origin = simd_make_float4( anchor( g, j ), V2{} );
				V4 w = carrier( g, j );
				w.w *= gain;
				dst[cursor++] = w;
			}
		}
		if ( gravitySize || bankWords_ ) {
			// The compact stream retains its 17-bit rain-mask address
			// space. A negative clock points to one trailing extension.
			dst[0].w = -float( cursor );
			const size_t extra = cursor++, gravityDirectory = gravitySize ? cursor : 0;
			if ( gravitySize )
				cursor += size_t( count );
			const size_t shore = bankWords_ ? cursor : 0;
			if ( shore )
				cursor += size_t( count );
			const size_t cuts = shore ? cursor : 0;
			if ( cuts )
				cursor += size_t( count );
			dst[extra] = V4{ float( clock ), float( gravityDirectory ), float( shore ), float( cuts ) };
			int frame = 0;
			for ( int i = 0; i < size_; ++i ) {
				const Grid& g = grid_[i];
				if ( !drawGrid( g ) && !visible[i].count && !g.wind.modes && !g.gravity.modes &&
					 !g.rain.variance && !g.bank )
					continue;
				const auto* old = history && !cut ? history->find( g.box.id ) : nullptr;
				auto* next = history && ( g.wind.modes || g.gravity.modes || g.rain.variance > 0 )
								 ? &frames[frame++]
								 : nullptr;
				if ( gravitySize )
					packGravity( g, dst, gravityDirectory + visible[i].index, cursor, old, next );
				if ( shore ) {
					auto& boundary = dst[cuts + visible[i].index];
					boundary = {};
					if ( g.aperture && drawGrid( g ) && !g.aperture->stencil.empty() ) {
						boundary.x = float( cursor );
						const auto& frozen = g.aperture->stencil;
						std::copy( frozen.begin(), frozen.end(), dst.begin() + cursor );
						cursor += frozen.size();
					}
					auto& info = dst[shore + visible[i].index];
					info = {};
					if ( g.bank ) {
						const float tension = response( g ).tensionNm;
						const float down = std::max( 0.f, -gravity_.z );
						const float lengthCm =
							down > 0 ? 100.f * std::sqrt( tension / ( g.box.densityKgM3 * down ) ) : 0.f;
						info = g.bank->header( cursor, lengthCm );
						const auto& page = g.bank->packet;
						std::copy( page.begin(), page.end(), dst.begin() + cursor );
						cursor += page.size();
					}
				}
			}
			if ( frame != used || cursor != need )
				throw std::logic_error( "Incorrect gravity page size" );
		}
		if ( history ) {
			std::copy_n( frames.begin(), used, history->previous_.begin() );
			history->count_ = used;
		}
		return cursor;
	}

	struct Balance {
		double rejectedM3{}, rejectedRainM3{}, rejectedArrivalM3{}, spilledM3{}, withdrawnM3{};
		double liquidM3{}, anomalyM3{}, displacedM3{}, rainM3{}, runoffM3{}, exchangeM3{};
		double sprayM3{}, airborneKg{}, exportedKg{}, sprayWorkJ{}, heldKg{}, evaporatedKg{}, vaporJ{},
			gasHeatJ{};
		double incidentM3{}, exposedM2{};
		double openM2{}, cutM3{}, replacedM3{}, phaseM3{};
		double culvertM3{}, outfallSentM3{}, outfallReceivedM3{}, benchM3{};
		std::array<double, 2> offeredNs{}, deliveredNs{}, wallNs{};
		float minimumDepthM{};
	};
	Balance balance() const {
		Balance b;
		const auto& q = field_.state.drops;
		b.airborneKg = q.airborneKg;
		b.heldKg = q.heldKg;
		b.evaporatedKg = q.evaporatedKg;
		b.vaporJ = q.vaporJ;
		b.gasHeatJ = q.gasHeatJ;
		b.exportedKg = q.exportedKg;
		b.sprayWorkJ = q.workJ;
		if ( !size_ )
			return b;
		double residual = 0.;
		b.minimumDepthM = grid_[0].depth;
		for ( int i = 0; i < size_; ++i ) {
			const Grid& g = grid_[i];
			const double open = storageM2( g );
			b.openM2 += open;
			b.cutM3 += double( g.depth ) * ( g.area() * g.count() - open );
			b.replacedM3 += g.replacedM3;
			b.phaseM3 += g.phaseM3;
			b.culvertM3 += g.culvertM3;
			b.benchM3 += g.benchM3;
			b.outfallSentM3 += g.outfallSentM3;
			b.outfallReceivedM3 += g.outfallReceivedM3;
			for ( int d = 0; d < 2; ++d ) {
				b.offeredNs[d] += g.offeredNs[d];
				b.deliveredNs[d] += g.deliveredNs[d];
				b.wallNs[d] += g.wallNs[d];
			}
			b.rainM3 += g.rainM3;
			b.incidentM3 += g.incidentM3;
			b.exposedM2 += receivingM2( g );
			b.runoffM3 += g.runoffM3;
			b.rejectedM3 += g.runoffM3;
			b.rejectedRainM3 += g.pool.rejectedRainM3;
			b.rejectedArrivalM3 += g.pool.rejectedArrivalM3;
			b.spilledM3 += g.pool.spilledM3;
			b.withdrawnM3 += g.pool.withdrawnM3;
			b.exchangeM3 += g.exchangeM3;
			b.sprayM3 += q.removedM3( g.box.id );
			for ( int j = g.first; j < g.first + g.count(); ++j ) {
				const Cell& c = field_.state.cells[j];
				if ( c.open <= 0 )
					continue;
				const double volume = mobileM( g, c ) * openAreaM2( g, c ) - residual;
				const double sum = b.liquidM3 + volume;
				residual = ( sum - b.liquidM3 ) - volume;
				b.liquidM3 = sum;
				b.anomalyM3 += ( double( c.rise ) + c.exchange + g.uniformM ) * openAreaM2( g, c );
				b.displacedM3 += double( c.solid ) * openAreaM2( g, c );
				b.minimumDepthM =
					std::min( b.minimumDepthM, float( double( g.depth ) + c.rise + c.exchange + g.uniformM ) );
			}
		}
		if ( b.openM2 <= 0 )
			b.minimumDepthM = 0;
		return b;
	}
	uint64_t digest() const {
		uint64_t hash = 14695981039346656037ull;
		const auto add = [&]( uint64_t word ) { hash = ( hash ^ word ) * 1099511628211ull; };
		for ( auto byte : source().uuid.bytes )
			add( byte );
		const auto real = [&]( float f ) { add( std::bit_cast<uint32_t>( f ) ); };
		const auto vector = [&]( V3 v ) {
			real( v.x );
			real( v.y );
			real( v.z );
		};
		const auto sites = [&]( const auto& list, int count ) {
			add( count );
			for ( int i = 0; i < count; ++i ) {
				add( list[i].id );
				vector( list[i].p );
			}
		};
		const auto& q = field_.state.drops;
		add( q.sequence );
		add( q.accountDigest );
		add( q.count );
		add( q.inFlight );
		add( std::bit_cast<uint64_t>( q.airborneKg ) );
		add( std::bit_cast<uint64_t>( q.exportedKg ) );
		if ( q.evaporatedKg || q.gasHeatJ || q.vaporJ ) {
			add( std::bit_cast<uint64_t>( q.evaporatedKg ) );
			add( std::bit_cast<uint64_t>( q.vaporJ ) );
			add( std::bit_cast<uint64_t>( q.gasHeatJ ) );
		}
		add( std::bit_cast<uint64_t>( q.workJ ) );
		if ( q.inFlight )
			for ( unsigned block = 0; block < q.used.size(); ++block )
				for ( uint64_t mask = q.used[block]; mask; mask &= mask - 1 ) {
					const auto& t = q.flights[64 * block + std::countr_zero( mask )];
					add( t.cargo.id );
					add( std::bit_cast<uint64_t>( t.cargo.kg ) );
					real( t.radiusCm );
					add( t.parcel.source );
					for ( auto byte : t.parcel.material.bytes )
						add( byte );
					add( std::bit_cast<uint64_t>( t.parcel.temperatureK ) );
					add( std::bit_cast<uint64_t>( t.parcel.pressurePa ) );
					real( t.parcel.densityKgM3 );
					real( t.parcel.tensionNm );
					if ( t.history.birthS >= 0. ) {
						add( std::bit_cast<uint64_t>( t.history.birthS ) );
						add( std::bit_cast<uint64_t>( t.history.original ) );
					}
					if ( t.parcel.material ) {
						add( std::bit_cast<uint64_t>( t.condensed.retained.enthalpyJ ) );
						add( std::bit_cast<uint64_t>( t.condensed.retained.saltKg ) );
						add( std::bit_cast<uint64_t>( t.condensed.iceKg ) );
						add( std::bit_cast<uint64_t>( t.condensed.densityKgM3 ) );
					}
				}
		q.walls.digest( add, vector, real );
		if ( q.heldCount ) {
			add( q.heldCount );
			add( std::bit_cast<uint64_t>( q.heldKg ) );
			for ( const auto& a : heldArrivals() ) {
				add( a.cargo.id );
				add( a.destination.source );
				for ( auto byte : a.destination.material.bytes )
					add( byte );
				add( std::bit_cast<uint64_t>( a.destination.temperatureK ) );
				add( std::bit_cast<uint64_t>( a.destination.pressurePa ) );
				real( a.destination.densityKgM3 );
				real( a.destination.tensionNm );
				add( a.receiver );
				add( unsigned( a.landing ) );
				real( a.fraction );
				vector( a.pointCm );
				vector( a.momentumNs );
				vector( a.relativeNs );
				if ( a.landing == water::Landing::Roof )
					vector( a.normal );
				if ( a.site >= 0 ) {
					add( uint64_t( a.site ) + 1 );
					add( std::bit_cast<uint64_t>( a.resident.massKg ) );
					add( std::bit_cast<uint64_t>( a.resident.saltKg ) );
					add( std::bit_cast<uint64_t>( a.resident.enthalpyJ ) );
				}
			}
		}
		add( q.strikes );
		for ( unsigned i = 0; i < q.strikes; ++i ) {
			const Strike& h = q.pending[i];
			add( h.id );
			add( h.reach );
			add( h.owner );
			vector( h.surfaceCm );
			vector( h.centreCm );
			vector( h.flowMps );
			vector( h.slipMps );
			vector( h.reactionNs );
			real( h.radiusCm );
			real( h.rimCm );
			real( h.start );
			real( h.entryNs );
			real( h.workJ );
			real( h.entrainedKg );
		}
		sites( previous_, lastCount_ );
		sites( current_, thisCount_ );
		vector( gravity_ );
		if ( tide_.network ) {
			add( tide_.forcing.size() );
			add( tide_.restricted );
			add( tide_.reopen );
			for ( const auto& port : tide_.forcing ) {
				add( port.id );
				add( port.reach );
				add( uint64_t( port.side ) );
				real( port.startCm );
				real( port.endCm );
				add( std::bit_cast<uint64_t>( port.headM ) );
				add( std::bit_cast<uint64_t>( port.supplyM3s ) );
			}
			for ( const auto& scale : tide_.response ) {
				add( std::bit_cast<uint64_t>( scale.drive ) );
				add( std::bit_cast<uint64_t>( scale.cap ) );
				add( std::bit_cast<uint64_t>( scale.reported ) );
			}
		}
		real( air_.x );
		real( air_.y );
		add( forcing_ );
		if ( airKgM3_ > 0.f ) {
			real( airKgM3_ );
			add( traction_ );
		}
		add( rainfall_.owns );
		real( rainfall_.requested );
		add( rainfall_.clock );
		if ( rainfall_.visible )
			for ( float x : rainfall_.recent )
				real( x );
		add( std::bit_cast<uint64_t>( originXcm_ ) );
		add( std::bit_cast<uint64_t>( originYcm_ ) );
		add( appliedCount_ );
		for ( int i = 0; i < appliedCount_; ++i )
			add( applied_[i] );
		add( restCount_ );
		for ( int i = 0; i < restCount_; ++i ) {
			const auto& r = rests_[i];
			add( r.id );
			vector( r.p );
			real( r.radius );
			real( r.volume );
			add( r.reach );
			add( r.deferred );
		}
		add( size_ );
		for ( int i = 0; i < size_; ++i ) {
			const Grid& g = grid_[i];
			add( g.box.id );
			vector( g.box.lowCm );
			vector( g.box.highCm );
			real( g.box.densityKgM3 );
			vector( g.box.currentMps );
			for ( auto byte : g.box.condition.material.bytes )
				add( byte );
			add( std::bit_cast<uint64_t>( g.box.condition.kelvin ) );
			add( std::bit_cast<uint64_t>( g.box.condition.surfacePa ) );
			add( std::bit_cast<uint64_t>( g.liquidState.surface.kelvin ) );
			add( g.nx );
			add( g.ny );
			add( g.active );
			add( g.dynamic );
			add( g.hasLiquid );
			add( g.depressed );
			add( g.windDigest );
			if ( g.wind.modes )
				g.incident.digest( real );
			if ( g.bank )
				add( g.bank->digest );
			digestGravity( g, add, real );
			add( g.skyDigest );
			add( g.rain.elapsed );
			real( g.rain.variance );
			real( g.rain.resolved );
			add( std::bit_cast<uint64_t>( g.incidentM3 ) );
			add( std::bit_cast<uint64_t>( g.uniformM ) );
			real( g.wakeOffset );
			add( g.wind.modes );
			if ( g.wind.modes ) {
				real( g.wind.restoringGravity );
				for ( double p : g.wind.phase )
					add( std::bit_cast<uint64_t>( p ) );
				for ( double p : g.wind.group )
					add( std::bit_cast<uint64_t>( p ) );
				for ( double p : g.wind.cross )
					add( std::bit_cast<uint64_t>( p ) );
				for ( double p : g.wind.shutter )
					add( std::bit_cast<uint64_t>( p ) );
				for ( float v : g.wind.variance )
					real( v );
			}
			for ( const Packet& w : g.packets ) {
				real( w.centreCm.x );
				real( w.centreCm.y );
				if ( simd_any( w.centreCm != w.launchCm ) ) {
					real( w.launchCm.x );
					real( w.launchCm.y );
				}
				real( w.radiusCm );
				real( w.amplitudeCm );
				real( w.kPerCm );
				real( w.phase );
				real( w.speedCmS );
				real( w.limitCm );
				if ( w.capCm > 0 ) {
					real( w.relaxCmS );
					real( w.capCm );
				}
			}
			real( g.dx );
			real( g.dy );
			real( g.depth );
			add( std::bit_cast<uint64_t>( g.rainM3 ) );
			add( std::bit_cast<uint64_t>( g.runoffM3 ) );
			add( std::bit_cast<uint64_t>( g.exchangeM3 ) );
			add( std::bit_cast<uint64_t>( g.replacedM3 ) );
			add( std::bit_cast<uint64_t>( g.phaseM3 ) );
			add( std::bit_cast<uint64_t>( g.phaseError ) );
			if ( g.pool.rimM != 0. || g.pool.spilledM3 != 0. || g.pool.withdrawnM3 != 0. || g.runoffM3 != 0. ) {
				add( std::bit_cast<uint64_t>( g.pool.rimM ) );
				add( std::bit_cast<uint64_t>( g.pool.spilledM3 ) );
				add( std::bit_cast<uint64_t>( g.pool.withdrawnM3 ) );
				add( std::bit_cast<uint64_t>( g.pool.rejectedRainM3 ) );
				add( std::bit_cast<uint64_t>( g.pool.rejectedArrivalM3 ) );
			}
			if ( g.benchM3 != 0. )
				add( std::bit_cast<uint64_t>( g.benchM3 ) );
			if ( g.culvertM3 != 0. || g.outfallSentM3 != 0. || g.outfallReceivedM3 != 0. ) {
				add( std::bit_cast<uint64_t>( g.culvertM3 ) );
				add( std::bit_cast<uint64_t>( g.outfallSentM3 ) );
				add( std::bit_cast<uint64_t>( g.outfallReceivedM3 ) );
			}
			add( g.wetSites );
			for ( int d = 0; d < 2; ++d ) {
				add( std::bit_cast<uint64_t>( g.offeredNs[d] ) );
				add( std::bit_cast<uint64_t>( g.deliveredNs[d] ) );
				add( std::bit_cast<uint64_t>( g.wallNs[d] ) );
			}
			add( g.active ? cellDigest( g ) : g.idleDigest );
		}
		return hash;
	}
};
} // namespace orra::physics
