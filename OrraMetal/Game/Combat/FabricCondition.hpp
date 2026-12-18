#pragma once
#include "Game/Runtime/Shared.h"
#include "Game/Characters/Nell/HandSkin.h"
#include "Game/Combat/FabricLayout.hpp"
#include <compare>
#include "Game/Physics/ContactExchange.hpp"

namespace orra::fabric {
namespace exchange = physics::exchange;

struct Binding {
	uint64_t owner, generation;
	bool matches( const exchange::Side& s ) const { return s.owner == owner && s.generation == generation; }
};
enum class State : uint8_t { Sound, Drawn, Slipping, Frayed, Torn, SeamOpen };
struct Condition {
	uint64_t cut = 0;
	V2 grid{};
	double dissipatedJ = 0, exposure = 0, sliding = 0;
	bool stitch = false, frayed = false, attached = false;
	State state() const {
		if ( exposure >= 1. )
			return stitch ? State::SeamOpen : State::Torn;
		if ( frayed )
			return State::Frayed;
		if ( stitch && sliding >= 1. )
			return State::Slipping;
		return attached ? State::Drawn : State::Sound;
	}
	bool open() const { return exposure >= 1.; }
};
// Only a committed assignment can enter the work ledger. Solve iterations,
// pressure samples and cloth relaxation cannot themselves pay for a rupture.
class Wear {
public:
	struct Receipt {
		exchange::Source source;
		uint64_t producer;
		uint32_t pair;
		auto operator<=>( const Receipt& ) const = default;
	};
	struct Row {
		uint32_t edge;
		Condition mark;
	};
	struct Saved {
		uint64_t owner{}, layout{}, through{};
		double allocatedJ{};
		std::vector<Receipt> seen;
		std::vector<Row> changes;
	};

private:
	struct Node {
		uint32_t site;
		double weight;
	};
	struct Tap {
		std::array<Node, 12> items{};
		unsigned count = 0;
		void add( unsigned site, double weight ) {
			if ( !( weight > 0 ) )
				return;
			for ( unsigned i = 0; i < count; ++i )
				if ( items[i].site == site ) {
					items[i].weight += weight;
					return;
				}
			items.at( count++ ) = { site, weight };
		}
	};
	struct Pull {
		unsigned index;
		double normal, tangent;
	};
	Binding binding;
	const DressStudy* attached = nullptr;
	std::shared_ptr<const Layout> layout;
	std::vector<unsigned> nearby, changed;
	std::vector<Pull> pulls;
	void attach( const DressStudy& s ) {
		if ( attached == &s && layout )
			return;
		auto next = std::make_shared<const Layout>( s );
		if ( layout && layout->key != next->key )
			throw std::invalid_argument( "Replaced cloth chart" );
		layout = std::move( next );
		attached = &s;
	}
	// Joined cuts may have different properties. Both ends share
	// one sewn constraint. A more susceptible edge limits that join
	// independently of which side happened to report the contact.
	static Profile material( const DressStudy& s, const weave::Edge& edge ) {
		Profile p = profile( s.panel.guide.at( edge.a ).fabric ).data;
		if ( edge.axis == weave::Axis::Stitch ) {
			const Profile& b = profile( s.panel.guide.at( edge.b ).fabric ).data;
			p.sewnJcm2 = std::min( p.sewnJcm2, b.sewnJcm2 );
			p.slipJcm2 = std::min( p.slipJcm2, b.slipJcm2 );
			p.wearAt = std::min( p.wearAt, b.wearAt );
		}
		return p;
	}
	static float integrity( const Condition& mark, const Profile& p ) {
		const double q = mark.open() ? 0. : mark.frayed ? ( 1. - mark.exposure ) / ( 1. - p.wearAt ) : 1.;
		return float( std::clamp( q, 0., 1. ) );
	}
	uint64_t latest = 0;
	// Paid material work left after opened, slack or unfavourably
	// oriented constraints stays with the garment. It cannot retroactively
	// turn into an injury, repeated shear or work on another link.
	long double allocated{}, spent{};
	std::vector<Receipt> seen;
	std::vector<Condition> marks;
	std::vector<weave::Bond> strength;
	struct View {
		Wear& wear;
		const DressStudy& s;
		const weave::Loom& loom;
		void update( const exchange::Batch& batch ) const { wear.update( s, loom, batch ); }
	};

public:
	explicit Wear( Binding b ) : binding( b ) {
		if ( !b.owner || !b.generation )
			throw std::invalid_argument( "Missing garment binding" );
	}
	bool accepts( Binding who, uint64_t tick, Receipt r ) const {
		return who.owner == binding.owner && who.generation == binding.generation && tick && r.producer &&
			   r.source != exchange::Source::Unknown && r.source <= exchange::Source::Liquid &&
			   ( tick > latest || ( tick == latest && !std::binary_search( seen.begin(), seen.end(), r ) ) );
	}
	auto observe( const DressStudy& s, const weave::Loom& loom ) {
		if ( !loom.initialized || loom.mark.size() != s.panel.guide.size() ||
			 loom.pull.size() != s.panel.edge.size() ||
			 ( !marks.empty() && marks.size() != s.panel.edge.size() ) )
			throw std::invalid_argument( "Unmatched cloth solution" );
		return View{ *this, s, loom };
	}
	long double allocatedJ() const { return allocated; }
	long double spentJ() const { return spent; }
	long double remainderJ() const { return allocated - spent; }
	Condition edge( size_t i ) const { return marks.empty() ? Condition{} : marks.at( i ); }
	std::span<const weave::Bond> bonds() const { return strength; }
	void release() {
		for ( auto i : changed )
			marks[i].attached = false;
	}
	// Owner is a stable garment identity. A volatile registry generation
	// is installed anew by the loader. No pointer or write token is saved.
	void visit( const auto& add ) const {
		auto words = [&]( uint64_t p ) {
			add( uint32_t( p ) );
			add( uint32_t( p >> 32 ) );
		};
		words( binding.owner );
		words( layout ? layout->key : 0 );
		words( latest );
		add( double( allocated ) );
		add( seen.size() );
		for ( auto x : seen ) {
			add( unsigned( x.source ) );
			words( x.producer );
			add( x.pair );
		}
		add( changed.size() );
		for ( auto i : changed ) {
			const auto& q = marks[i];
			add( i );
			words( q.cut );
			add( q.grid.x );
			add( q.grid.y );
			add( q.dissipatedJ );
			add( q.exposure );
			add( q.sliding );
			add( q.stitch );
			add( q.frayed );
			add( q.attached );
		}
	}
	Saved save() const {
		Saved out{ binding.owner, layout ? layout->key : 0, latest, double( allocated ), seen, {} };
		out.changes.reserve( changed.size() );
		for ( auto i : changed )
			out.changes.push_back( { i, marks[i] } );
		std::sort( out.changes.begin(), out.changes.end(),
				   []( const auto& x, const auto& y ) { return x.edge < y.edge; } );
		std::sort( out.seen.begin(), out.seen.end() );
		return out;
	}
	static Wear restore( Binding b, const DressStudy& s, const Saved& image ) {
		Wear state( b );
		const auto reject = []() { throw std::invalid_argument( "Invalid garment condition archive" ); };
		if ( image.owner != b.owner || image.changes.size() > s.panel.edge.size() ||
			 image.seen.size() > 65536 || !( image.allocatedJ >= 0 && std::isfinite( image.allocatedJ ) ) )
			reject();
		if ( image.layout ) {
			state.attach( s );
			if ( state.layout->key != image.layout )
				reject();
		} else if ( !image.changes.empty() || image.allocatedJ > 0. )
			reject();
		state.latest = image.through;
		state.allocated = image.allocatedJ;
		for ( const auto& id : image.seen ) {
			if ( !id.producer || id.source == exchange::Source::Unknown ||
				 id.source > exchange::Source::Liquid ||
				 ( !state.seen.empty() && !( state.seen.back() < id ) ) )
				reject();
			state.seen.push_back( id );
		}
		if ( !image.changes.empty() ) {
			state.marks.resize( s.panel.edge.size() );
			state.strength.resize( s.panel.edge.size() );
		}
		for ( const auto& [i, m] : image.changes ) {
			if ( i >= s.panel.edge.size() || ( !state.changed.empty() && state.changed.back() >= i ) ||
				 !m.cut || m.cut > DressStudy::Cuts ||
				 !( m.dissipatedJ > 0 && std::isfinite( m.dissipatedJ ) ) ||
				 !( m.exposure > 0. && m.exposure <= 1. && m.sliding >= 0. && m.sliding <= 1. ) ||
				 ( m.attached && m.open() ) )
				reject();
			const auto& edge = s.panel.edge[i];
			const auto& cut = s.cut[m.cut - 1];
			const auto p = material( s, edge );
			if ( !Layout::loadBearing( edge.axis ) || m.stitch != ( edge.axis == weave::Axis::Stitch ) ||
				 m.frayed != ( m.exposure >= p.wearAt ) ||
				 !( m.grid.x >= 0 && m.grid.x < cut.columns && m.grid.y >= 0 && m.grid.y <= cut.rows - 1 ) ||
				 ( atGuide( s, edge.a ).cut != m.cut && atGuide( s, edge.b ).cut != m.cut ) )
				reject();
			state.changed.push_back( i );
			state.spent += m.dissipatedJ;
			state.marks[i] = m;
			state.strength[i].tensile = integrity( m, p );
		}
		if ( state.spent > state.allocated + 1.e-10 * state.allocated )
			reject();
		state.allocated = std::max( state.spent, state.allocated );
		return state;
	}

private:
	static bool address( const DressStudy& s, const exchange::Side& side, Tap& tap ) {
		const auto& chart = *side.chart;
		auto matches = [&]( const PanelAddress& p ) {
			return p.cut == chart.cut && p.material == *side.material &&
				   simd_distance( p.grid, chart.grid ) < 1.e-5f;
		};
		try {
			if ( !chart.triangle ) {
				if ( !matches( atGuide( s, chart.site ) ) )
					return false;
				tap.add( chart.site, 1. );
			} else {
				const auto& [ids, b] = *chart.triangle;
				if ( !matches( onTriangle( s, ids, b ) ) )
					return false;
				const double sum = double( b.x ) + b.y + b.z;
				for ( unsigned corner = 0; corner < 3; ++corner ) {
					const auto it =
						std::lower_bound( s.pins.begin(), s.pins.end(), ids[corner],
										  []( const DressPin& p, uint32_t id ) { return p.site < id; } );
					if ( it == s.pins.end() || it->site != ids[corner] )
						return false;
					const double u = ( it->st & 65535u ) / 65535., v = ( it->st >> 16 ) / 65535.;
					for ( int k = 0; k < 4; ++k )
						tap.add( it->tap( k ), double( b[corner] ) / sum * ( ( k & 1 ) ? u : 1. - u ) *
												   ( ( k & 2 ) ? v : 1. - v ) );
				}
			}
		} catch ( const std::invalid_argument& ) {
			return false;
		}
		return true;
	}
	void update( const DressStudy& s, const weave::Loom& loom, const exchange::Batch& batch ) {
		if ( !exchange::valid( batch ) )
			return;
		const auto& first = batch.rows.front();
		const Receipt id{ batch.source, batch.producer, first.pair };
		if ( !accepts( binding, first.tick, id ) ||
			 ( !binding.matches( first.a ) && !binding.matches( first.b ) ) )
			return;
		if ( layout && attached != &s )
			attach( s );
		if ( first.tick != latest ) {
			seen.clear();
			latest = first.tick;
		}
		if ( seen.size() >= 65536 )
			throw std::length_error( "Too many garment contacts in one step" );
		seen.insert( std::lower_bound( seen.begin(), seen.end(), id ), id );
		for ( const auto& row : batch.rows ) {
			if ( row.phase != exchange::Phase::First && row.phase != exchange::Phase::Persisting )
				continue;
			if ( binding.matches( row.a ) )
				resolve( s, loom, row, row.a, 1.f );
			if ( binding.matches( row.b ) )
				resolve( s, loom, row, row.b, -1.f );
		}
	}
	void resolve( const DressStudy& s, const weave::Loom& loom, const exchange::Observation& row,
				  const exchange::Side& side, float sign ) {
		if ( !side.chart || !side.material || !side.areaCm2 || !side.allocated ||
			 !( side.allocated->dissipatedJ > 0 ) || !row.impulse )
			return;
		Tap tap{};
		if ( !address( s, side, tap ) )
			return;
		const auto& chart = *side.chart;
		const auto& bill = *side.allocated;
		attach( s );
		allocated += bill.dissipatedJ;
		const auto& impulse = *row.impulse;
		const V3 normal = row.normal * sign;
		const V3 tangent = impulse.tangentNs * sign;
		const float length = simd_length( tangent );
		const V3 drag = length > 0 ? tangent / length : V3{};
		// The tensile direction points out of the settled edge at the
		// loaded endpoint. Normal and sliding work are disjoint budgets.
		// A fan of incident links may never multiply either one.
		// Access each touched link once in the original constraint
		// order, including when both endpoints received interpolated taps.
		nearby.clear();
		for ( unsigned n = 0; n < tap.count; ++n ) {
			auto links = layout->around( tap.items[n].site );
			nearby.insert( nearby.end(), links.begin(), links.end() );
		}
		std::sort( nearby.begin(), nearby.end() );
		nearby.erase( std::unique( nearby.begin(), nearby.end() ), nearby.end() );
		pulls.clear();
		double sumN = 0, sumT = 0;
		for ( unsigned i : nearby ) {
			const auto& line = s.panel.edge[i];
			if ( !strength.empty() && strength[i].open() )
				continue;
			if ( line.axis != weave::Axis::Stitch && line.axis != weave::Axis::Fill &&
				 line.axis != weave::Axis::Warp )
				continue;
			const auto& solved = loom.pull[i];
			if ( !( solved.lambda < 0.f && std::isfinite( solved.lambda ) && solved.target >= 0.f ) )
				continue;
			double delta = 0.;
			for ( unsigned j = 0; j < tap.count; ++j ) {
				const auto& node = tap.items[j];
				if ( node.site == line.a )
					delta += node.weight;
				if ( node.site == line.b )
					delta -= node.weight;
			}
			if ( !delta )
				continue;
			const V3 axis = loom.mark.at( line.a ).point - loom.mark.at( line.b ).point;
			const float gap = simd_length( axis );
			if ( !( gap > solved.target && std::isfinite( gap ) ) )
				continue;
			const V3 draw = ( delta > 0.f ? axis : -axis ) / gap;
			const auto component = [&]( V3 v ) {
				const double c = std::clamp( double( simd_dot( draw, v ) ), 0., 1. );
				return c * c * std::abs( delta );
			};
			const double n = impulse.normalNs > 0 ? component( normal ) : 0, t = component( drag );
			if ( !( n > 0 || t > 0 ) )
				continue;
			sumN += n;
			sumT += t;
			pulls.push_back( { i, n, t } );
		}
		for ( const auto& a : pulls ) {
			const double shear = bill.slidingJ * a.tangent / std::max( 1., sumT );
			const double work = ( bill.dissipatedJ - bill.slidingJ ) * a.normal / std::max( 1., sumN ) + shear;
			if ( !( work > 0 ) )
				continue;
			const auto& edge = s.panel.edge[a.index];
			const auto axis = edge.axis;
			const auto p = material( s, edge );
			const bool seam = axis == weave::Axis::Stitch;
			const double rate = seam ? p.sewnJcm2 : axis == weave::Axis::Fill ? p.fillJcm2 : p.warpJcm2;
			if ( marks.empty() ) {
				marks.resize( s.panel.edge.size() );
				strength.resize( marks.size() );
			}
			auto& mark = marks[a.index];
			if ( !mark.cut ) {
				changed.insert( std::lower_bound( changed.begin(), changed.end(), a.index ), a.index );
				mark.cut = chart.cut;
				mark.grid = chart.grid;
				mark.stitch = seam;
			}
			// Integrate only to first rupture, including a crossing
			// inside one step. Previously a whole payment could be
			// assigned after the last intact thread had let go.
			const double capacity = *side.areaCm2 * rate;
			const double remaining = capacity * ( 1. - mark.exposure );
			const double consume = std::min( remaining, work );
			if ( !( consume > 0. && std::isfinite( capacity ) ) )
				continue;
			spent += consume;
			mark.dissipatedJ += consume;
			mark.exposure = consume == remaining ? 1. : mark.exposure + consume / capacity;
			const double tangential = consume * ( shear / work );
			mark.sliding = std::min( 1., mark.sliding + tangential / *side.areaCm2 / p.slipJcm2 );
			mark.frayed |= mark.exposure >= p.wearAt;
			mark.attached = !mark.open();
			// Frayed capacity declines from the authored onset to
			// complete release. Intact edges retain their exact response.
			strength[a.index].tensile = integrity( mark, p );
		}
	}
};
} // namespace orra::fabric
