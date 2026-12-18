#pragma once
#include "Game/Physics/BenchSection.hpp"
#include "Game/Physics/Boundary.hpp"
#include "Game/Physics/WaterReceipts.hpp"
#include <map>
#include <bit>
#include <tuple>
#include <span>
#include <utility>
#include <vector>

namespace orra::physics::water {
// The five channel rectangles retain their actual stock. These additional
// sites hold only water that crossed a measured face, beyond the channel.
class BenchFlood {
	using Survey = environment::Bench;
	using Content = basin::Cohort;
	using Site = std::pair<uint64_t, int>;
	using Pair = std::tuple<Site, Site, double, double>;
	using Skin = bench::Waterline;
	static constexpr double pitch = bench::pitch;
	static constexpr double dt = 1. / SimulationHz;

public:
	static constexpr int lanes = bench_skin::lanes();
	static constexpr int wordsPerPage = bench_skin::wordsPerPage();
	static constexpr int stations( unsigned r ) { return bench_skin::stations( int( r ) ); }
	// Existing two-dimensional survey API reports absolute elevation.
	// The 3D witness below uses simulation-local centimetres throughout.
	struct Sample {
		bool valid{}, wet{};
		float surfaceCm{}, depthCm{}, wetFraction{};
		V2 velocityMps{};
		double densityKgM3{};
	};
	// Geometry only, in simulation-local centimetres. A dry site can
	// still own valid stone. Never infer contact from the page alone.
	struct Support {
		uint64_t parcel{};
		int site = -1;
		float bedCm{}, stoneCm{}, surfaceCm{}, columnCm{}, depthCm{};
		bool aboveBed{};
		bool available() const { return site >= 0; }
		bool funded() const { return columnCm > 0.f; }
		bool wet() const { return funded() && aboveBed && depthCm > 0.f; }
		bool intersects( float radiusCm = 0.f ) const {
			return funded() && aboveBed && radiusCm >= 0.f && std::isfinite( radiusCm ) && depthCm >= -radiusCm;
		}
		// Project an independently measured interval on this support.
		// A strict pose read remains dry beneath a stone, even when a
		// finite vertical interval straddles that edge.
		float overlapCm( float lowerZ, float upperZ ) const {
			if ( !( funded() && upperZ > lowerZ && std::isfinite( lowerZ ) && std::isfinite( upperZ ) ) )
				return 0.f;
			return std::max( 0.f, std::min( surfaceCm, upperZ ) - std::max( bedCm, lowerZ ) );
		}
		float fraction( float lowerZ, float upperZ ) const {
			const float paid = overlapCm( lowerZ, upperZ );
			return paid > 0.f ? float( std::min( 1., double( paid ) / ( double( upperZ ) - lowerZ ) ) ) : 0.f;
		}
	};
	// A funded vertical column at a surveyed point. The normal is the
	// water plane, never a collision normal on a chipped kerb.
	struct Witness {
		FluidSample water{};
		V3 normal{};
		float bedCm{}, stoneCm{};
		uint64_t parcel{};
		int site = -1;
		bool available() const { return site >= 0; }
		bool wet() const { return water.valid && water.depthCm > 0.f; }
		// Radius along this vertical support only. No extrapolation to
		// another XY location or through a covered lip.
		bool intersects( float radiusCm = 0.f ) const {
			return water.valid && radiusCm >= 0.f && std::isfinite( radiusCm ) && water.depthCm >= -radiusCm;
		}
	};
	struct WorkBalance {
		double availableJ{}, liftJ{}, normalJ{}, budgetJ{}, kineticJ{}, dissipatedJ{};
		double limitNs{}, inwardNs{}, wallNs{};
		uint64_t returns{}, impulses{};
	};
	struct Balance {
		WorkBalance work{};
		double intoM3{}, returnedM3{}, mobileM3{}, parkedM3{}, crossPageM3{};
		Content into{}, returned{}, mobile{}, parked{};
		double errorM3() const { return ( intoM3 - returnedM3 ) - ( mobileM3 + parkedM3 ); }
		double errorKg() const {
			return ( into.quantity.massKg - returned.quantity.massKg ) -
				   ( mobile.quantity.massKg + parked.quantity.massKg );
		}
	};

private:
	struct Load {
		double volume{};
		Content parcel{};
		double density() const { return volume > 0. ? parcel.quantity.massKg / volume : 0.; }
		void add( double m3, const Content& cargo ) {
			volume += m3;
			parcel += cargo;
		}
	};
	struct Motion {
		ViscousColumn modes{};
		float speed{};
	};
	struct Delivery {
		V2 inward{};
		double joules{}, impulse{};
	};
	struct Node {
		int port = -1;
		Site key{};
		// A core node is a read-through pressure port. No core parcel
		// is ever retained in a shelf between two observations.
		bool core{};
		double area{};
		int curve = -1, word = -1, channel = -1;
		float nu{};
		Skin stage{};
		Load stock{};
		V2 velocity{};
		int first = -1, last = -1;
		uint64_t visit{};
		double fractions{}, sent{};
		// Opening value only. Retained and remounted density always derives
		// from the paid cargo at the time of the next solve or query.
		double densityKgM3{};
		Load pending{};
		bool changed{};
	};
	struct Face {
		int a, b;
		V2 normal;
		float width, stride;
		bench::Crest sill{};
		Motion flow{};
		double order{};
		bool queued{};
		int nextA = -1, nextB = -1;
		double windowLow{}, windowHigh{};
		int& next( int i ) { return i == a ? nextA : nextB; }
		int next( int i ) const { return i == a ? nextA : nextB; }
	};
	struct Page {
		int x{}, y{}, first{};
		uint64_t key{};
		std::array<int, 4> hosts{ { -1, -1, -1, -1 } };
		bool cross{};
		size_t start{};
		std::pair<int, int> xy() const { return { x, y }; }
	};
	struct Channel {
		uint64_t id{};
		const liquids::Profile* material{};
		double pressurePa{};
		int count{};
		float length{}, width{}, nu{};
		// Negative and positive sides in parcel-low coordinates.
		std::array<std::vector<int>, 2> taps;
		struct Tap {
			int face, slot;
		};
		std::vector<Tap> faces;
		std::vector<float> hydraulic;
		bool alongX{};
		double uniformM{};
		bool check = true;
	};
	std::vector<Node> sites_;
	std::vector<V4> words_;
	std::vector<Face> faces_;
	std::vector<Channel> channels_;
	std::vector<bench::Curve> curves_;
	std::vector<Page> pages_;
	std::map<Site, Load> parked_;
	std::map<Pair, Motion> paused_;
	// Preserve available capacity across replay copies. The graph bounds
	// both sets without per-interval growth or allocation.
	struct Work {
		std::vector<int> entries;
		size_t count{};
		void reset( size_t capacity ) {
			entries.resize( capacity );
			count = 0;
		}
		void clear() { count = 0; }
		bool empty() const { return !count; }
		auto begin() const { return entries.begin(); }
		auto end() const { return entries.begin() + count; }
		void push_back( int id ) {
			if ( count == entries.size() )
				throw std::logic_error( "Duplicate bench work" );
			entries[count++] = id;
		}
	} queued_, touched_;
	Load intake_{}, sent_{};
	double crossPageM3_{};
	WorkBalance work_{};
	std::vector<Delivery> inward_;
	uint64_t visit_{}, revision_{};
	V3 origin_{};

	// A replay observes the physical chart, suspended mass, active plume
	// and the next work order. It ignores spare vector capacity, the last
	// issued upload revision, scratch pressure reads and addresses.
	struct Signature {
		uint64_t h{};
		static uint64_t mix( uint64_t x ) {
			x ^= x >> 30;
			x *= 0xbf58476d1ce4e5b9ull;
			x ^= x >> 27;
			x *= 0x94d049bb133111ebull;
			return x ^ ( x >> 31 );
		}
		void number( uint64_t x ) {
			h = std::rotl( h ^ x, 27 ) * 0x9e3779b97f4a7c15ull + 0x517cc1b727220a95ull;
		}
		void real( double x ) { number( std::bit_cast<uint64_t>( x ) ); }
		void real( float x ) { number( std::bit_cast<uint32_t>( x ) ); }
		void xy( V2 q ) {
			real( q.x );
			real( q.y );
		}
		void site( const Site& q ) {
			number( q.first );
			number( q.second );
		}
		void parcel( const Load& q ) {
			real( q.volume );
			real( q.parcel.quantity.massKg );
			real( q.parcel.quantity.saltKg );
			real( q.parcel.quantity.enthalpyJ );
			real( q.parcel.originalKg );
			real( q.parcel.birthKgS );
		}
		void motion( const Motion& u ) {
			real( u.speed );
			xy( u.modes.fast );
		}
		uint64_t done() const { return mix( h ); }
	};
	uint64_t stationary_{}, moving_{};
	Signature order_{};
	static uint64_t stockKey( const Node& n ) {
		if ( n.core || !n.stock.volume )
			return 0;
		Signature s{ 0x54877fd921640355ull };
		s.site( n.key );
		s.parcel( n.stock );
		s.real( n.stage.levelM );
		s.real( n.stage.fraction );
		s.xy( n.velocity );
		return s.done();
	}
	static uint64_t velocityKey( int j, const Face& f ) {
		if ( !f.flow.speed && !simd_any( f.flow.modes.fast != 0.f ) )
			return 0;
		Signature s{ 0xeb5ac3d27ed59001ull };
		s.number( j );
		s.motion( f.flow );
		return s.done();
	}
	uint64_t stationaryKey() const {
		Signature s{ 0x8c8714f9e0460317ull };
		s.number( pages_.size() );
		for ( const auto& p : pages_ ) {
			s.number( p.key );
			s.number( p.x );
			s.number( p.y );
			s.number( p.cross );
			for ( int h : p.hosts )
				s.number( h < 0 ? 0 : channels_[h].id );
			for ( int j = 0; j < wordsPerPage; ++j ) {
				const auto& n = sites_[p.first + j];
				s.real( n.area );
				s.real( n.nu );
				s.number( n.channel );
				if ( n.curve < 0 ) {
					s.number( 0 );
					continue;
				}
				const auto& c = curves_[n.curve];
				s.real( c.planM2 );
				s.real( c.flatM2 );
				s.real( c.solidM3 );
				s.real( c.top );
				s.number( c.raised.size() + 1 );
				for ( const auto& h : c.raised ) {
					s.real( h.planM2 );
					s.real( h.low );
					s.real( h.high );
				}
			}
		}
		s.number( channels_.size() );
		for ( const auto& c : channels_ ) {
			s.number( c.id );
			for ( uint8_t b : c.material->uuid.bytes )
				s.number( b );
			s.real( c.pressurePa );
			s.number( c.count );
			s.number( c.alongX );
			s.real( c.length );
			s.real( c.width );
			s.real( c.nu );
			s.number( c.faces.size() );
			for ( const auto& t : c.faces ) {
				s.number( t.face );
				s.number( t.slot );
			}
		}
		s.number( faces_.size() );
		for ( const auto& f : faces_ ) {
			s.site( sites_[f.a].key );
			s.site( sites_[f.b].key );
			s.xy( f.normal );
			s.real( f.width );
			s.real( f.stride );
			for ( float z : f.sill.z )
				s.real( z );
			s.real( f.sill.floor );
			s.real( f.windowLow );
			s.real( f.windowHigh );
		}
		s.number( parked_.size() );
		for ( const auto& [site, load] : parked_ ) {
			s.site( site );
			s.parcel( load );
		}
		s.number( paused_.size() );
		for ( const auto& [pair, flow] : paused_ ) {
			const auto& [a, b, l, h] = pair;
			s.site( a );
			s.site( b );
			s.real( l );
			s.real( h );
			s.motion( flow );
		}
		return s.done();
	}
	uint64_t movingKey() const {
		uint64_t result = 0;
		for ( const auto& n : sites_ )
			result ^= stockKey( n );
		for ( size_t i = 0; i < faces_.size(); ++i )
			result ^= velocityKey( int( i ), faces_[i] );
		return result;
	}
	uint64_t replayKey( uint64_t fixed, uint64_t dynamic, Signature order ) const {
		if ( pages_.empty() && parked_.empty() && paused_.empty() && !intake_.volume && !sent_.volume )
			return 0;
		Signature s{ 0x36698d781a360d17ull };
		s.number( fixed );
		s.number( dynamic );
		s.number( order.done() );
		s.number( queued_.count );
		s.real( origin_.x );
		s.real( origin_.y );
		s.real( origin_.z );
		for ( const auto& c : channels_ ) {
			s.number( c.check );
			s.real( c.uniformM );
		}
		s.parcel( intake_ );
		s.parcel( sent_ );
		s.real( crossPageM3_ );
		s.real( work_.availableJ );
		s.real( work_.liftJ );
		s.real( work_.normalJ );
		s.real( work_.budgetJ );
		s.real( work_.kineticJ );
		s.real( work_.dissipatedJ );
		s.real( work_.limitNs );
		s.real( work_.inwardNs );
		s.real( work_.wallNs );
		s.number( work_.returns );
		s.number( work_.impulses );
		return s.done();
	}

	static constexpr int lane( int run, int i, int side, int j ) {
		return bench_skin::runCell( run, i, side, j );
	}
	static constexpr int corner( int sx, int sy, int ix, int iy ) {
		return bench_skin::cornerCell( sx, sy, ix, iy );
	}
	static V3 surveyLow( const Page& p ) { return V3{ p.x * City::block, p.y * City::block, 0 }; }
	static V2 axis( bool x, int sign ) { return x ? V2{ float( sign ), 0 } : V2{ 0, float( sign ) }; }
	static int sideIndex( int sign ) { return sign > 0 ? 1 : 0; }
	const Page* page( int x, int y ) const {
		const std::pair key{ x, y };
		const auto p = std::lower_bound( pages_.begin(), pages_.end(), key,
										 []( const Page& a, const auto& b ) { return a.xy() < b; } );
		return p != pages_.end() && p->xy() == key ? &*p : nullptr;
	}
	void schedule( int j ) {
		auto& f = faces_[j];
		if ( !f.queued ) {
			f.queued = true;
			queued_.push_back( j );
			order_.number( j );
		}
	}
	void wake( const Node& n ) {
		const int address = int( &n - sites_.data() );
		for ( int i = n.first; i >= 0; i = faces_[i].next( address ) )
			schedule( i );
	}
	void region( Node& n, int pageSite, const Page& p, double area, int channel, int profile = -1 ) {
		if ( n.area > 0. )
			throw std::logic_error( "Overlapping bench support" );
		n.word = int( p.start ) + pageSite;
		n.key = { p.key, pageSite };
		n.area = area;
		n.channel = channel;
		n.nu = channels_[channel].nu;
		n.curve = profile;
		if ( auto at = parked_.find( n.key ); at != parked_.end() ) {
			n.stock = at->second;
			n.stage = level( n, n.stock.volume );
			parked_.erase( at );
		}
	}
	Skin level( const Node& n, double m3 ) const {
		if ( !( m3 > 0. ) )
			return {};
		return n.curve >= 0 ? curves_[n.curve].level( m3 ) : Skin{ m3 / n.area, 1. };
	}
	double below( const Node& n, double h ) const {
		if ( !( h > 0. ) )
			return 0.;
		return n.curve >= 0 ? curves_[n.curve].below( h ).volumeM3 : n.area * h;
	}
	int edge( int a, int b, V2 normal, float width, float stride, bench::Crest crest = {} ) {
		const int f = int( faces_.size() );
		if ( !( width > 0.f && stride > 0.f && sites_[a].area > 0. && sites_[b].area > 0. ) )
			throw std::logic_error( "Unsupported lateral reach" );
		faces_.push_back( { a, b, normal, width, stride, crest } );
		// Preserve stable insertion order even for a face divided
		// among several disjoint outlets. No per-site fan limit.
		for ( int i : { a, b } ) {
			auto& n = sites_[i];
			if ( n.last < 0 )
				n.first = f;
			else
				faces_[n.last].next( i ) = f;
			n.last = f;
		}
		return f;
	}

	int host( const FluidWorld::SectionSample& g, int r ) {
		const bool x = bench_skin::alongX( r );
		const auto fill = g.box.condition;
		const auto* liquid = ::engine::physics::thermo::catalog::find( fill.material );
		if ( !liquid || !basin::compatible( *liquid, liquids::fresh ) )
			throw std::domain_error( "Interceptor requires an aqueous carrier" );
		const auto at = liquids::evaluate( *liquid, fill.kelvin, fill.surfacePa );
		const int j = int( channels_.size() );
		auto& source = channels_.emplace_back();
		source.id = g.box.id;
		source.material = liquid;
		source.pressurePa = fill.surfacePa;
		source.nu = float( at.viscosityPaS / at.densityKgM3 );
		source.count = x ? g.nx : g.ny;
		source.alongX = x;
		source.hydraulic.resize( 2 * size_t( source.count ) );
		source.length = x ? g.dxM : g.dyM;
		source.width = x ? g.dyM : g.dxM;
		for ( int side : { -1, 1 } ) {
			auto& tap = source.taps[sideIndex( side )];
			tap.reserve( source.count );
			for ( int i = 0; i < source.count; ++i ) {
				const int col = x ? i : ( side < 0 ? 0 : g.nx - 1 ), row = x ? ( side < 0 ? 0 : g.ny - 1 ) : i;
				tap.push_back( int( sites_.size() ) );
				Node& n = sites_.emplace_back();
				n.key = { source.id, row * g.nx + col };
				n.area = double( source.length ) * source.width;
				n.nu = source.nu;
				n.core = true;
				n.port = int( inward_.size() );
				inward_.push_back( { axis( !x, -side ) } );
			}
		}
		return j;
	}
	void survey( const City& city, const City::Parcel& lot, const FluidWorld& world ) {
		using namespace bench_skin;
		Page p{ lot.x, lot.y, 0, boundaryPage( lot ) };
		const auto boundaries = city.boundaries( lot );
		int found = 0;
		for ( size_t i = 0; i < boundaries.size(); ++i ) {
			const auto& b = boundaries[i];
			if ( b.matter != City::Matter::Water ||
				 std::abs( ( b.centre.z - b.half.z ) - Survey::floorCm ) > .003f )
				continue;
			const auto id = liquidId( city, lot, uint32_t( i ) );
			const auto g = world.sectionAt( id );
			if ( g.first < 0 )
				continue;
			const auto lo = b.centre.xy - b.half.xy, hi = b.centre.xy + b.half.xy;
			const auto same = []( float u, float v ) { return std::abs( u - v ) < .01f; };
			if ( same( b.half.x, innerCm() ) && same( b.half.y, innerCm() ) && same( b.centre.x, crossX() ) &&
				 same( b.centre.y, crossY() ) ) {
				p.cross = true;
				continue;
			}
			for ( int r = 0; r < 4; ++r ) {
				const auto& arm = Survey::runs[r];
				const int d = arm.alongX ? 0 : 1, c = 1 - d;
				const float length = outerCm() - innerCm();
				const float start = arm.startCm > 0.f ? arm.startCm - length : arm.startCm;
				const float end = arm.endCm < parcelCm() ? arm.endCm + length : arm.endCm;
				if ( !same( lo[d], start ) || !same( hi[d], end ) || !same( b.centre[c], arm.midCm ) ||
					 !same( b.half[c], innerCm() ) )
					continue;
				if ( p.hosts[r] >= 0 )
					throw std::logic_error( "Duplicate collector ribbon" );
				p.hosts[r] = host( g, r );
				++found;
				break;
			}
		}
		if ( !found )
			return;
		p.first = int( sites_.size() );
		p.start = words_.size();
		words_.resize( p.start + wordsPerPage, V4{} );
		sites_.resize( sites_.size() + wordsPerPage );
		pages_.push_back( p );
	}
	// A core may use a different hydraulic pitch or straddle the end
	// of an arm. Connect only the shared positive width of each face.
	void throat( const FluidWorld& water, HydraulicPage::Scratch& scratch, Channel& c, int r, int side, int to,
				 double a, double b, const Survey* shoulder ) {
		using namespace bench_skin;
		const auto& taps = c.taps[sideIndex( side )];
		const auto& arm = Survey::runs[r];
		const double lip = outerCm() - innerCm();
		const double low = arm.startCm > 0 ? arm.startCm - lip : arm.startCm;
		const double high = arm.endCm < parcelCm() ? arm.endCm + lip : arm.endCm;
		const double ds = ( high - low ) / c.count;
		const int from = std::max( 0, int( ( a - low ) / ds ) - 1 );
		for ( int j = from; j < c.count; ++j ) {
			const double start = low + j * ds;
			if ( start > b + ds )
				break;
			const int site = sites_[taps[j]].key.second;
			water.benchOpening( c.id, site, arm.alongX ? 1 : 0, side, low, start, low + ( j + 1 ) * ds, scratch,
								[&]( double lowCm, double highCm ) {
									const double l = std::max( lowCm, a ), u = std::min( highCm, b );
									if ( !( u > l ) )
										return;
									const auto crest =
										shoulder ? bench::Crest::survey( *shoulder, l, u ) : bench::Crest{};
									const int f =
										edge( taps[j], to, axis( !arm.alongX, side ), float( .01 * ( u - l ) ),
											  float( .5 * ( pitch + c.width ) ), crest );
									faces_[f].windowLow = l;
									faces_[f].windowHigh = u;
									c.faces.push_back( { f, j + sideIndex( side ) * c.count } );
								} );
		}
	}
	void build( const Page& p, const FluidWorld& water, HydraulicPage::Scratch& scratch ) {
		using namespace bench_skin;
		for ( int r = 0; r < 4; ++r ) {
			if ( p.hosts[r] < 0 )
				continue;
			const auto& arm = Survey::runs[r];
			auto& c = channels_[p.hosts[r]];
			const int count = stations( r );
			for ( int side : { -1, 1 } ) {
				const auto shoulder = Survey::at( surveyLow( p ), arm, float( side ) );
				for ( int i = 0; i < count; ++i ) {
					const double a = stationCm( r, i ), b = stationCm( r, i + 1 ), length = .01 * ( b - a );
					const int slope = int( curves_.size() );
					curves_.emplace_back( shoulder, a, b );
					for ( int j = 0; j < lanes; ++j ) {
						const int word = lane( r, i, side, j ), here = p.first + word;
						region( sites_[here], word, p, pitch * length, p.hosts[r], j ? -1 : slope );
						if ( i )
							edge( here - 2 * lanes, here, axis( arm.alongX, 1 ), float( pitch ),
								  float( length ) );
						if ( j )
							edge( here - 1, here, axis( !arm.alongX, side ), float( length ), float( pitch ) );
						else
							throat( water, scratch, c, r, side, here, a, b, &shoulder );
					}
				}
			}
		}
		if ( !p.cross )
			return;
		for ( int sx : { -1, 1 } )
			for ( int sy : { -1, 1 } ) {
				const int a = sx < 0 ? 0 : 1, b = sy < 0 ? 2 : 3;
				if ( p.hosts[a] < 0 && p.hosts[b] < 0 )
					continue;
				const int host = p.hosts[a] >= 0 ? p.hosts[a] : p.hosts[b];
				for ( int y = 0; y < lanes; ++y )
					for ( int x = 0; x < lanes; ++x ) {
						const int word = corner( sx, sy, x, y ), index = p.first + word;
						region( sites_[index], word, p, pitch * pitch, host );
						if ( x )
							edge( index - 1, index, axis( true, sx ), float( pitch ), float( pitch ) );
						if ( y )
							edge( index - lanes, index, axis( false, sy ), float( pitch ), float( pitch ) );
						const auto join = [&]( int r, int dir, int side, int along, int across, float mid ) {
							if ( p.hosts[r] < 0 )
								return;
							auto& c = channels_[p.hosts[r]];
							if ( across == 0 ) {
								const double t = innerCm() + double( laneCm() ) * along;
								const double v = along + 1 == lanes
													 ? outerCm()
													 : innerCm() + double( laneCm() ) * ( along + 1 );
								const double p0 = mid + dir * t, p1 = mid + dir * v;
								throat( water, scratch, c, r, side, index, std::min( p0, p1 ),
										std::max( p0, p1 ), nullptr );
							}
							if ( along == lanes - 1 ) {
								const int i = dir < 0 ? stations( r ) - 1 : 0;
								const int other = p.first + lane( r, i, side, across );
								const double stride =
									.005 * ( laneCm() + stationCm( r, i + 1 ) - stationCm( r, i ) );
								edge( index, other, axis( alongX( r ), dir ), float( pitch ), float( stride ) );
							}
						};
						join( a, sx, sy, x, y, crossX() );
						join( b, sy, sx, y, x, crossY() );
					}
			}
	}
	void seam( const Page& p, int r, int x, int y ) {
		if ( p.hosts[r] < 0 )
			return;
		const auto* q = page( x, y );
		if ( !q || q->hosts[r - 1] < 0 )
			return;
		const double stride = .005 * ( bench_skin::stationCm( r, 1 ) - bench_skin::stationCm( r, 0 ) +
									   bench_skin::stationCm( r - 1, stations( r - 1 ) ) -
									   bench_skin::stationCm( r - 1, stations( r - 1 ) - 1 ) );
		for ( int side : { -1, 1 } )
			for ( int j = 0; j < lanes; ++j ) {
				const int a = p.first + lane( r, stations( r ) - 1, side, j );
				const int b = q->first + lane( r - 1, 0, side, j );
				edge( a, b, axis( bench_skin::alongX( r ), 1 ), float( pitch ), float( stride ) );
			}
	}

	Node& touch( int i, const FluidWorld& water, const Receipts& paid ) {
		auto& n = sites_[i];
		if ( n.visit != visit_ ) {
			n.visit = visit_;
			n.changed = false;
			n.fractions = n.sent = 0.;
			n.pending = {};
			touched_.push_back( i );
			if ( n.core ) {
				auto& ingress = inward_[n.port];
				ingress.joules = ingress.impulse = 0.;
				const auto s = water.benchSection( n.key.first, n.key.second );
				n.area = s.areaM2;
				n.stock.volume = s.mobileM3;
				n.stage = { s.stageM, s.mobileM3 > 0. ? 1. : 0. };
				n.densityKgM3 = s.mobileM3 > 0. ? paid.read( n.key.first, n.key.second ).density() : 0.;
			} else
				n.densityKgM3 = n.stock.density();
		}
		return n;
	}
	static void scale( Motion& u, float ratio ) {
		u.speed *= ratio;
		u.modes.fast *= ratio;
	}
	// Pressure is measured over the *same* crest from either side.
	// The discharge cap is the critical specific energy of the free
	// branch, not a head bonus on top of a flooded inertial exchange.
	void propose( Face& f, const FluidWorld& water, const Receipts& paid, float gravity, float loss ) {
		auto& a = touch( f.a, water, paid );
		auto& b = touch( f.b, water, paid );
		auto& u = f.flow;
		f.order = 0.;
		if ( !( a.area > 0. && b.area > 0. ) ) {
			u = {};
			return;
		}
		const float left = f.sill.depth( float( a.stage.levelM ) ),
					right = f.sill.depth( float( b.stage.levelM ) );
		const float high = std::max( left, right );
		float drive = left - right;
		if ( left > 0.f && right > 0.f && a.densityKgM3 != b.densityKgM3 ) {
			const double capA = a.core ? a.stock.volume / a.area : a.stage.levelM;
			const double capB = b.core ? b.stock.volume / b.area : b.stage.levelM;
			drive = float( double( drive ) + f.sill.densityHead( a.stage.levelM, b.stage.levelM, a.densityKgM3,
																 b.densityKgM3, capA, capB ) );
		}
		// Match the carrier's pressure and speed retirement scales.
		// Do not put an overtopping front to sleep until it has paid
		// its first receiver or the hydraulic drive is actually gone.
		if ( !( high > 0.f ) ||
			 ( ( left > 0.f ) == ( right > 0.f ) && std::abs( drive ) <= 1.e-5f &&
			   std::abs( u.speed ) <= 1.e-4f && simd_reduce_max( simd_abs( u.modes.fast ) ) <= 1.e-4f ) ) {
			u = {};
			return;
		}
		const float h = .5f * ( left + right );
		if ( !( h * h > std::numeric_limits<float>::min() ) ) {
			u = {};
			return;
		}
		const float meanNu = ( a.nu * left + b.nu * right ) / ( left + right );
		const float limit = .22f * f.stride / float( dt );
		u.modes.update( u.speed, 0.f, 1.f, gravity * drive / f.stride, 0.f, meanNu / ( h * h ), loss,
						float( dt ), limit );
		if ( u.speed == 0.f )
			return;
		const bool forward = u.speed > 0.f;
		auto& src = forward ? a : b;
		const float depth = forward ? left : right;
		const float tail = forward ? right : left;
		if ( !( depth > 0.f && src.stock.volume > 0. ) ) {
			u = {};
			return;
		}
		if ( tail < ( 2.f / 3.f ) * depth && gravity > 0.f ) {
			const float critical = ( 2.f / 3.f ) * std::sqrt( ( 2.f / 3.f ) * gravity * depth );
			if ( critical < std::abs( u.speed ) )
				scale( u, critical / std::abs( u.speed ) );
		}
		const double above = src.core ? src.area * ( src.stage.levelM - f.sill.floor )
									  : src.stock.volume - below( src, f.sill.floor );
		const double available = std::min( src.stock.volume, above );
		if ( !( available > 0. ) ) {
			u = {};
			return;
		}
		const double order = dt * double( f.width ) * depth * std::abs( u.speed );
		const double amount = std::min( order, available );
		if ( amount < order )
			scale( u, float( amount / order ) );
		// At any given crest, the sum of demands at or above it is
		// bounded by the stock physically accessible from that head.
		src.fractions += amount / available;
		f.order = forward ? amount : -amount;
	}
	// Settle withdrawals before *any* returns. Only the opening contents
	// of a control volume can travel during this pressure interval.
	void pay( Face& f, FluidWorld& water, Receipts& paid, float gravity ) {
		const bool forward = f.order > 0.;
		auto& src = sites_[forward ? f.a : f.b];
		auto& dst = sites_[forward ? f.b : f.a];
		constexpr double margin = 1. - 32. * std::numeric_limits<double>::epsilon();
		const double factor = src.fractions > margin ? margin / src.fractions : 1.;
		const double volume = std::abs( f.order ) * factor;
		const double stock = src.stock.volume - src.sent;
		if ( !( stock - volume < stock && stock >= volume && volume > 0. ) ||
			 !( dst.stock.volume + dst.pending.volume + volume > dst.stock.volume + dst.pending.volume ) ) {
			f.flow = {};
			return;
		}
		Content cargo{};
		if ( src.core ) {
			const auto [id, j] = src.key;
			cargo = paid.reserveProvenance( id, j, volume );
			if ( !( cargo.quantity.massKg > 0. ) || water.benchTransfer( id, j, -volume ) != -volume ) {
				f.flow = {};
				return;
			}
			intake_.add( volume, cargo );
		} else {
			cargo = src.stock.parcel.portion( volume / src.stock.volume );
			if ( !( cargo.quantity.massKg > 0. ) ) {
				f.flow = {};
				return;
			}
		}
		if ( dst.core ) {
			const auto [id, j] = dst.key;
			const auto before = water.benchSection( id, j );
			if ( water.benchTransfer( id, j, volume ) != volume ) {
				f.flow = {};
				return;
			}
			paid.paid( id, j, cargo, volume, false );
			sent_.add( volume, cargo );
			const auto after = water.benchSection( id, j );
			const double hi = src.sent > 0. ? level( src, stock ).levelM : src.stage.levelM;
			const double lo = level( src, stock - volume ).levelM;
			const double z = src.curve >= 0 ? curves_[src.curve].between( lo, hi ) : .5 * ( lo + hi );
			const auto q = bench::budget( f.sill, cargo.quantity.massKg, std::abs( f.flow.speed ) * factor,
										  gravity, z, lo, .5 * ( before.stageM + after.stageM ), after.stageM );
			auto& ingress = inward_[dst.port];
			ingress.joules += q.limitJ;
			ingress.impulse += q.limitNs;
			work_.availableJ += q.availableJ;
			work_.liftJ += q.liftJ;
			work_.normalJ += q.normalJ;
			work_.budgetJ += q.limitJ;
			work_.limitNs += q.limitNs;
			work_.dissipatedJ += q.availableJ - q.limitJ;
			++work_.returns;
		} else {
			dst.pending.add( volume, cargo );
			if ( !src.core && src.key.first != dst.key.first )
				crossPageM3_ += volume;
		}
		scale( f.flow, float( factor ) );
		src.sent += volume;
		src.changed = dst.changed = true;
	}
	// Both incident velocities point in world XY. Each directional
	// mean is weighted by actual face length, including split taps.
	V2 velocity( const Node& n ) const {
		V2 u{}, w{};
		const int site = int( &n - sites_.data() );
		for ( int i = n.first; i >= 0; i = faces_[i].next( site ) ) {
			const auto& f = faces_[i];
			u += f.normal * ( f.width * f.flow.speed );
			w += simd_abs( f.normal ) * f.width;
		}
		return V2{ w.x > 0.f ? u.x / w.x : 0.f, w.y > 0.f ? u.y / w.y : 0.f };
	}
	void write( const Node& n ) {
		words_[n.word] = n.stock.volume > 0. ? V4{ float( 100. * n.stage.levelM ), n.velocity.x, n.velocity.y,
												   float( n.stage.fraction ) }
											 : V4{};
	}
	bool finish( Node& n, FluidWorld& water ) {
		bool changed = n.changed;
		if ( n.core ) {
			const auto& d = inward_[n.port];
			if ( d.joules > 0. ) {
				const auto q = water.benchIssue( n.key.first, n.key.second, d.inward, d.impulse, d.joules );
				work_.kineticJ += q.kineticJ;
				work_.dissipatedJ += d.joules - q.kineticJ;
				work_.inwardNs += q.impulseNs;
				work_.wallNs += q.wallNs;
				work_.impulses += q.impulseNs > 0.;
			}
		} else {
			if ( n.changed ) {
				if ( n.sent > 0. ) {
					const double rest = n.stock.volume - n.sent;
					if ( rest < 0. )
						throw std::logic_error( "Bench donor overdrawn" );
					n.stock.parcel = n.stock.parcel.portion( rest / n.stock.volume );
					n.stock.volume = rest;
				}
				n.stock.add( n.pending.volume, n.pending.parcel );
				n.stage = level( n, n.stock.volume );
			}
			const V2 speed = n.stock.volume > 0. ? velocity( n ) : V2{};
			changed |= simd_any( speed != n.velocity );
			n.velocity = speed;
			if ( changed )
				write( n );
		}
		if ( n.changed )
			wake( n );
		return changed;
	}
	// Height of water-accessible stone, including a possible dry lip
	// between a point and the exterior walk that owns the store.
	struct Bed {
		float connected{}, stone{};
	};
	static Bed bank( const Page& p, V2 point, int ordinal ) {
		using namespace bench_skin;
		if ( ordinal >= before( 4 ) || ordinal % lanes != 0 )
			return {};
		const int r = ordinal < before( 1 ) ? 0 : ordinal < before( 2 ) ? 1 : ordinal < before( 3 ) ? 2 : 3;
		const auto& arm = Survey::runs[r];
		const float t = arm.alongX ? point.x : point.y;
		const float d = ( arm.alongX ? point.y : point.x ) - arm.midCm;
		const auto shoulder = Survey::at( surveyLow( p ), arm, d < 0.f ? -1.f : 1.f );
		const auto cut = shoulder.atCm( std::clamp( t, arm.startCm, arm.endCm ) );
		const float x = std::clamp( std::abs( d ), innerCm(), outerCm() );
		const float stone = cut.heightCm( x );
		float z = stone;
		for ( size_t j = 0; j < cut.count; ++j )
			if ( cut.points[j].x > x )
				z = std::max( z, cut.points[j].y );
		return { z, stone };
	}

	Pair key( const Face& f ) const { return { sites_[f.a].key, sites_[f.b].key, f.windowLow, f.windowHigh }; }

public:
	// Reconnect only on a hydraulic stream change. Suspend the paid
	// liquid and motion on each absent site and join by physical
	// identity. No age reset, replayed rain, or time catch-up.
	void connect( const City& city, V3 originCm, const FluidWorld& water ) {
		for ( const auto& n : sites_ )
			if ( !n.core && n.stock.volume > 0. )
				parked_[n.key] = n.stock;
		for ( const auto& f : faces_ ) {
			if ( f.flow.speed != 0.f || simd_any( f.flow.modes.fast != 0.f ) )
				paused_[key( f )] = f.flow;
		}
		origin_ = originCm;
		sites_.clear();
		inward_.clear();
		words_.clear();
		faces_.clear();
		curves_.clear();
		pages_.clear();
		channels_.clear();
		queued_.clear();
		order_ = {};
		touched_.clear();
		for ( const auto& p : city.parcels() )
			survey( city, p, water );
		std::sort( pages_.begin(), pages_.end(),
				   []( const Page& p, const Page& q ) { return p.xy() < q.xy(); } );
		HydraulicPage::Scratch scratch;
		for ( const auto& p : pages_ )
			build( p, water, scratch );
		for ( const auto& p : pages_ ) {
			seam( p, 1, p.x + 1, p.y );
			seam( p, 3, p.x, p.y + 1 );
		}
		queued_.reset( faces_.size() );
		touched_.reset( sites_.size() );
		for ( auto& f : faces_ ) {
			if ( paused_.empty() )
				break;
			auto found = paused_.find( key( f ) );
			if ( found != paused_.end() ) {
				f.flow = found->second;
				paused_.erase( found );
			}
		}
		// A changed local opening kills its old momentum. A paused
		// connection survives only while both owners are absent.
		if ( !paused_.empty() ) {
			const auto live = [&]( uint64_t key ) {
				for ( const auto& p : pages_ )
					if ( p.key == key )
						return true;
				for ( const auto& c : channels_ )
					if ( c.id == key )
						return true;
				return false;
			};
			std::erase_if( paused_, [&]( const auto& e ) {
				return live( std::get<0>( e.first ).first ) || live( std::get<1>( e.first ).first );
			} );
		}
		for ( auto& n : sites_ )
			if ( !n.core && n.stock.volume > 0. ) {
				n.velocity = velocity( n );
				write( n );
				wake( n );
			}
		stationary_ = stationaryKey();
		moving_ = movingKey();
		++revision_;
	}
	void shift( V3 deltaCm ) {
		// Hydraulic and posed coordinates both add delta.
		origin_ -= deltaCm;
		++revision_;
	}
	bool needsStep( const FluidWorld& water ) const {
		if ( !queued_.empty() )
			return true;
		for ( const auto& c : channels_ )
			if ( c.check || water.benchActive( c.id, c.uniformM ) )
				return true;
		return false;
	}
	void step( FluidWorld& water, Receipts& paid, V3 gravityMps2 ) {
		for ( auto& c : channels_ )
			if ( c.check || water.benchActive( c.id, c.uniformM ) ) {
				c.uniformM = water.benchLevels( c.id, c.alongX, c.hydraulic );
				for ( const auto& t : c.faces ) {
					const auto& f = faces_[t.face];
					if ( f.queued )
						continue;
					// A closed contact has zero mobile depth on either
					// side. Never cull a surviving transient, including
					// reverse flow in a low carrier after recession.
					if ( c.hydraulic[t.slot] > f.sill.floor ||
						 float( sites_[f.b].stage.levelM ) > f.sill.floor || f.flow.speed != 0.f ||
						 simd_any( f.flow.modes.fast != 0.f ) )
						schedule( t.face );
				}
				c.check = false;
			}
		if ( queued_.empty() )
			return;
		if ( !paid.bound() )
			throw std::logic_error( "Bench requires a charged hydraulic resident set" );
		++visit_;
		touched_.clear();
		const float gravity = std::max( 0.f, -gravityMps2.z );
		const float loss = water.source().data.bulkDecayPerS;
		for ( int i : queued_ ) {
			moving_ ^= velocityKey( i, faces_[i] );
			propose( faces_[i], water, paid, gravity, loss );
		}
		water.withExchanges(
			[&]( const FluidWorld::Exchange& e ) {
				if ( e.source != FluidWorld::Supply::Bench )
					throw std::logic_error( "Unexpected lateral source" );
				if ( e.signedM3 < 0. )
					paid.markOff( e );
			},
			[&] {
				for ( int i : queued_ ) {
					auto& f = faces_[i];
					if ( f.order != 0. && ( f.order > 0. || !sites_[f.a].core ) )
						pay( f, water, paid, gravity );
				}
				for ( int i : queued_ ) {
					auto& f = faces_[i];
					if ( f.order < 0. && sites_[f.a].core )
						pay( f, water, paid, gravity );
					moving_ ^= velocityKey( i, f );
					f.queued = false;
				}
			} );
		queued_.clear();
		order_ = {};
		bool dirty = false;
		for ( int i : touched_ ) {
			auto& n = sites_[i];
			const auto prior = stockKey( n );
			dirty |= finish( n, water );
			moving_ ^= prior ^ stockKey( n );
		}
		if ( dirty )
			++revision_;
	}
	uint64_t revision() const { return revision_; }
	uint64_t digest() const { return replayKey( stationary_, moving_, order_ ); }
	// Full scan for diagnostics only. Never required by live playback.
	uint64_t auditDigest() const {
		Signature ordered{};
		for ( int i : queued_ )
			ordered.number( i );
		return replayKey( stationaryKey(), movingKey(), ordered );
	}
	template <class Fn> void forEachPage( Fn&& fn ) const {
		for ( const auto& p : pages_ )
			fn( p.x, p.y );
	}
	size_t pack( int x, int y, std::span<V4> out ) const {
		if ( out.size() < size_t( wordsPerPage ) )
			throw std::length_error( "Interceptor surface buffer" );
		const auto* p = page( x, y );
		if ( !p ) {
			std::fill_n( out.begin(), wordsPerPage, V4{} );
			return 0;
		}
		std::copy_n( words_.data() + p->start, wordsPerPage, out.begin() );
		return wordsPerPage;
	}

private:
	struct Located {
		const Node* node{};
		const V4* page{};
		Bed terrain{};
		float heightCm{};
	};
	Located locate( V3 localCm ) const {
		if ( !std::isfinite( localCm.x + localCm.y ) )
			return {};
		const double x = double( localCm.x ) + origin_.x, y = double( localCm.y ) + origin_.y;
		if ( !( std::abs( x ) < double( std::numeric_limits<int>::max() ) &&
				std::abs( y ) < double( std::numeric_limits<int>::max() ) ) )
			return {};
		const auto* p = page( int( std::floor( x / City::block ) ), int( std::floor( y / City::block ) ) );
		if ( !p )
			return {};
		const V2 xy = localCm.xy + ( origin_ - surveyLow( *p ) ).xy;
		const int j = bench_skin::owner( xy );
		if ( j < 0 )
			return {};
		const auto& n = sites_[p->first + j];
		if ( !( n.area > 0. ) )
			return {};
		const auto* data = words_.data() + p->start;
		return { &n, data, bank( *p, xy, j ), bench_skin::levelCm( data, j, xy ) };
	}
	float slabZ() const { return bench_skin::slabCm() - origin_.z; }
	Support supportAt( const Located& q, float pointZ ) const {
		Support s{};
		if ( !q.node )
			return s;
		const auto& n = *q.node;
		s.parcel = n.key.first;
		s.site = n.key.second;
		s.bedCm = slabZ() + q.terrain.connected;
		s.stoneCm = slabZ() + q.terrain.stone;
		s.surfaceCm = slabZ() + q.heightCm;
		s.aboveBed = pointZ >= s.bedCm;
		if ( s.surfaceCm > s.bedCm && n.stock.volume > 0. && n.stock.parcel.quantity.massKg > 0. ) {
			s.columnCm = s.surfaceCm - s.bedCm;
			s.depthCm = s.surfaceCm - pointZ;
		}
		return s;
	}

public:
	Support support( V3 localCm ) const {
		return std::isfinite( localCm.z ) ? supportAt( locate( localCm ), localCm.z ) : Support{};
	}
	Sample sample( V3 localCm ) const {
		const auto q = locate( localCm );
		if ( !q.node )
			return {};
		const auto& n = *q.node;
		const float depth = n.stock.volume > 0. ? std::max( 0.f, q.heightCm - q.terrain.connected ) : 0.f;
		return { true,
				 depth > 0.f,
				 bench_skin::slabCm() + q.heightCm,
				 depth,
				 float( n.stage.fraction ),
				 depth > 0.f ? n.velocity : V2{},
				 depth > 0.f ? n.stock.density() : 0. };
	}
	// Vertical read with the same signed-depth convention as the carrier.
	// This cannot move stock, register a collision or change its phase.
	Witness witness( V3 localCm, V3 gravityMps2, double seconds ) const {
		Witness w{};
		if ( !std::isfinite( localCm.z ) || !std::isfinite( gravityMps2.z ) ||
			 !( seconds >= 0. && std::isfinite( seconds ) ) )
			return w;
		const auto q = locate( localCm );
		const auto s = supportAt( q, localCm.z );
		w.parcel = s.parcel;
		w.site = s.site;
		w.bedCm = s.bedCm;
		w.stoneCm = s.stoneCm;
		// Do not promote a sub-ULP film to a positive 3D interval,
		// or interpret the spent shelf below a steep stone as water.
		if ( !s.funded() || !s.aboveBed )
			return w;
		const auto& n = *q.node;
		const float top = s.surfaceCm;
		const auto& contents = n.stock.parcel;
		const auto& host = channels_[n.channel];
		const auto& material = *host.material;
		const auto result = liquids::advance( material, host.pressurePa, contents.quantity );
		if ( !( result.phase.liquidKg > 0. ) )
			return w;
		liquids::State state{};
		state.profile = &material;
		state.surface = liquids::atPhase( material, host.pressurePa, result.phase );
		// Mass and measured hydraulic volume remain authoritative until
		// a thermal owner actually pays a volume or phase adjustment.
		state.surface.densityKgM3 = n.stock.density();
		FluidBox section{};
		section.lowCm.z = w.bedCm;
		section.condition.material = material.uuid;
		w.water = state.sample( section, localCm, top, V3{ n.velocity.x, n.velocity.y, 0.f },
								std::max( 0.f, -gravityMps2.z ) );
		w.water.salinityGkg = result.phase.salinityGkg;
		w.water.meanAgeSeconds = contents.age( seconds );
		w.water.fractionOriginal = float( contents.original() );
		// Gross and renewal rates are unavailable on a shelf.
		// Leave hasTransport false until both rates are observed here.
		const auto g = bench_skin::gradient( q.page, w.site );
		w.normal = simd_normalize( V3{ -g.x, -g.y, 1.f } );
		return w;
	}
	Balance balance() const {
		Balance b;
		b.work = work_;
		b.crossPageM3 = crossPageM3_;
		b.intoM3 = intake_.volume;
		b.into = intake_.parcel;
		b.returnedM3 = sent_.volume;
		b.returned = sent_.parcel;
		for ( const auto& n : sites_ )
			if ( !n.core && n.stock.volume > 0. ) {
				b.mobileM3 += n.stock.volume;
				b.mobile += n.stock.parcel;
			}
		for ( const auto& pair : parked_ ) {
			b.parkedM3 += pair.second.volume;
			b.parked += pair.second.parcel;
		}
		return b;
	}
};
} // namespace orra::physics::water
