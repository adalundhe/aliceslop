#pragma once
#include "Game/Physics/HydraulicPage.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <vector>

namespace orra::physics::water {
// Port intervals increase along +Y (west/east) or +X (south/north) from
// the low corner in box cm. Heads use one physical signed elevation datum
// in metres across all connected charts. A positive capacity is inward.
// Exterior quality, heat, resident tracer and return are owned by the port.
enum class Side : uint8_t { West, East, South, North };
struct Port {
	uint64_t id{}, reach{};
	Side side{};
	float startCm{}, endCm{};
	double headM{}, supplyM3s{};
	bool sameBoundary( const Port& p ) const {
		return id == p.id && reach == p.reach && side == p.side && startCm == p.startCm && endCm == p.endCm;
	}
	bool operator==( const Port& ) const = default;
};
inline int axis( Side side ) {
	return int( side ) >> 1;
}
inline bool positive( Side side ) {
	return ( int( side ) & 1 ) != 0;
}

// For a steady pressure gradient with no-slip bed and shear-free top,
// u_bar = -g*tau*grad(H). nu is kinematic viscosity, beta is the same
// linear bulk loss as in ViscousColumn. Do not subtract two near-equal
// numbers in the thin-layer limit.
inline double pressureMobility( double h, double nu, double beta ) {
	const double t = h * h / nu, s = t * beta;
	if ( s < 1.e-4 )
		return t * ( 1. / 3. + s * ( -2. / 15. + s * ( 17. / 315. - s * 62. / 2835. ) ) );
	const double x = std::sqrt( s );
	return ( 1. - std::tanh( x ) / x ) / beta;
}

// Immutable unit response to a relative head pattern. Uniform shifts,
// amplitude changes and exact reversals reuse the same response, including
// all fixed cuts. Reading the tide needs no global simulation tick.
struct PassagePressure {
	struct Node {
		int chart{}, site{}, region = -1;
		double out{};
		// Signed projected unit velocity on the four full-pitch faces,
		// with positive x and y independent of which side owns the face.
		std::array<double, 4> velocity{};
	};
	struct Link {
		int a{}, b{}; // canonical lower -> upper, negative b encodes exterior
		bool north{};
		double widthM{}, depthM{}, conductance{}, q{};
	};
	struct Region {
		double span{}, peak{};
		uint64_t charts{};
		int datum{}, pivot{};
	};
	struct EdgeRate {
		int port{}, region{};
		double inward{}, outward{};
	};
	std::vector<Node> nodes;
	std::vector<Link> links;
	std::vector<Region> regions;
	std::vector<EdgeRate> ports;
	struct Shape {
		int region, port;
		double relative;
	};
	std::vector<Shape> pattern;
	uint64_t charts{};
	int iterations{}, factors{};
	double maxDivergence{};

	// Only the intersection of the named interval with the actual
	// connected edge openings is a boundary. Blocked skin is impermeable
	// even if the author supplied a larger nominal interval.
	static double clearWidth( const HydraulicPage::Half& half, double lo, double hi,
							  HydraulicPage::Scratch& scratch ) {
		if ( hi <= lo || half.site.open <= 0 )
			return 0;
		auto& events = scratch.breaks;
		events = { lo, hi };
		half.project( scratch.edges, events );
		if ( scratch.edges.empty() && !half.site.edge )
			return hi - lo;
		scratch.sorted( events );
		double open = 0;
		for ( size_t j = 1; j < events.size(); ++j ) {
			const double a = std::max( lo, events[j - 1] ), b = std::min( hi, events[j] );
			if ( b > a && half.cover( ( a + b ) * .5, scratch.edges ) == HydraulicPage::none )
				open += b - a;
		}
		return open;
	}
	static double span( std::span<const Port> p ) {
		double diff = 0;
		for ( const auto& v : p ) {
			const double d = v.headM - p.front().headM;
			if ( std::abs( d ) > std::abs( diff ) )
				diff = d;
		}
		return diff;
	}
	bool samePattern( std::span<const Port> p ) const {
		for ( const auto& q : pattern ) {
			const auto& r = regions[q.region];
			const double datum = p[r.datum].headM;
			const double delta = p[r.pivot].headM - datum;
			const double h = p[q.port].headM - datum;
			if ( delta == 0. ? h != 0. : h / delta != q.relative )
				return false;
		}
		return true;
	}
	struct Row {
		double diagonal{}, rhs{}, p{}, residual{}, direction{}, product{};
		int first = -1, parent = -1, root = -1, position{};
	};
	struct Neighbour {
		int edge, next;
	};
	struct Circuit {
		size_t first, end;
		double base{}, range{};
	};
	// Minimize sum( q^2/(2*K) ) - sum_port( H*q_in ) under exact signed
	// continuity. K = depth * open width / sum(half pitch / tau).
	// The pressure unknowns are the continuity multipliers. A connected
	// component without a port has no right-hand side or free-current mode.
	void solve( std::span<const Port> supplied ) {
		if ( !std::isfinite( span( supplied ) ) )
			throw std::invalid_argument( "Nonfinite port head difference" );
		std::vector<Row> rows( nodes.size() );
		std::vector<Neighbour> adjacency;
		adjacency.reserve( 2 * links.size() );
		const auto push = [&]( int node, int edge ) {
			auto& a = rows[node];
			adjacency.push_back( { edge, a.first } );
			a.first = int( adjacency.size() ) - 1;
			a.diagonal += links[edge].conductance;
		};
		for ( size_t e = 0; e < links.size(); ++e ) {
			const auto& link = links[e];
			push( link.a, int( e ) );
			if ( link.b >= 0 )
				push( link.b, int( e ) );
		}
		std::vector<int> order, flowOrder;
		std::vector<Circuit> circuits;
		order.reserve( nodes.size() );
		for ( size_t seed = 0; seed < links.size(); ++seed ) {
			const auto& start = links[seed];
			if ( start.b >= 0 || rows[start.a].root >= 0 )
				continue;
			const int rid = int( regions.size() );
			rows[start.a].root = rid;

			const int datum = -1 - start.b;
			int pivot = datum;
			double diff = 0.;
			const auto probes = pattern.size();
			const size_t begin = order.size();
			order.push_back( start.a );
			uint64_t mask = 0;
			for ( size_t i = begin; i < order.size(); ++i ) {
				const int j = order[i];
				mask |= uint64_t{ 1 } << nodes[j].chart;
				nodes[j].region = rid;
				for ( int v = rows[j].first; v >= 0; v = adjacency[v].next ) {
					const auto& l = links[adjacency[v].edge];
					if ( l.b < 0 ) {
						const int port = -1 - l.b;
						const double h = supplied[port].headM - supplied[datum].headM;
						pattern.push_back( { rid, port, h } );
						if ( std::abs( h ) > std::abs( diff ) ) {
							diff = h;
							pivot = port;
						}
						continue;
					}
					const int other = j == l.a ? l.b : l.a;
					if ( rows[other].root >= 0 )
						continue;
					rows[other].root = rid;

					order.push_back( other );
				}
			}
			double low = 0., high = 0.;
			for ( size_t i = probes; i < pattern.size(); ++i ) {
				auto& value = pattern[i].relative;
				if ( diff != 0. )
					value /= diff;
				low = std::min( low, value );
				high = std::max( high, value );
			}
			regions.push_back( { high - low, 0., mask, datum, pivot } );
			circuits.push_back( { begin, order.size(), low, high - low } );
		}
		std::vector<double> workspace;
		for ( size_t index = 0; index < circuits.size(); ++index ) {
			const auto& c = circuits[index];
			if ( c.range == 0. )
				continue;
			const auto& region = regions[index];
			const double H = supplied[region.datum].headM;
			const double dH = supplied[region.pivot].headM - H;
			const auto relative = [&]( int port ) { return ( supplied[port].headM - H ) / dH; };
			const auto each = [&]( auto&& fn ) {
				for ( size_t k = c.first; k < c.end; ++k )
					fn( order[k], rows[order[k]] );
			};
			const auto incident = [&]( int j, auto&& fn ) {
				for ( int v = rows[j].first; v >= 0; v = adjacency[v].next )
					fn( links[adjacency[v].edge] );
			};
			double rho = 0.;
			each( [&]( int j, Row& a ) {
				incident( j, [&]( const Link& l ) {
					if ( l.b < 0 )
						a.rhs += l.conductance * ( relative( -1 - l.b ) - c.base );
				} );
				a.residual = a.rhs;
				a.direction = a.residual / a.diagonal;
				rho += a.residual * a.direction;
			} );
			// Breadth-first numbering bounds the graph bandwidth by the
			// width of the wet front in an elongated channel. Use a local
			// band factor when the dense envelope fits a bounded scratch
			// page. Very broad fronts keep the sparse Krylov path.
			const auto bandFactor = [&]() {
				const int n = int( c.end - c.first );
				for ( int i = 0; i < n; ++i )
					rows[order[c.first + i]].position = i;
				int band = 0;
				each( [&]( int j, const Row& a ) {
					incident( j, [&]( const Link& l ) {
						if ( l.a == j && l.b >= 0 )
							band = std::max( band, std::abs( a.position - rows[l.b].position ) );
					} );
				} );
				const int stride = band + 1;
				const size_t words = size_t( stride + 1 ) * n;
				if ( band > 64 || words > 128 * 1024 )
					return false;
				// Store the upper triangle in compact row bands. During
				// elimination carry the right-hand side alongside U^T.
				workspace.assign( words, 0. );
				double* const matrix = workspace.data();
				double* const load = matrix + size_t( stride ) * n;
				each( [&]( int j, const Row& a ) {
					double* const row = matrix + stride * a.position;
					row[0] = a.diagonal;
					load[a.position] = a.rhs;
					incident( j, [&]( const Link& l ) {
						const auto k = l.a == j ? l.b : l.a;
						if ( k >= 0 && rows[k].position > a.position )
							row[rows[k].position - a.position] -= l.conductance;
					} );
				} );
				for ( int i = 0; i < n; ++i ) {
					double* const row = matrix + stride * i;
					if ( !( row[0] > 0. && std::isfinite( row[0] ) ) )
						throw std::runtime_error( "Unconstrained port pressure" );
					const int last = std::min( band, n - 1 - i );
					const double scale = 1. / std::sqrt( row[0] );
					row[0] = scale;
					load[i] *= scale;
					for ( int j = 1; j <= last; ++j )
						row[j] *= scale;
					for ( int j = 1; j <= last; ++j ) {
						const double v = row[j];
						if ( v == 0. )
							continue;
						double* const next = row + j * stride;
						for ( int k = j; k <= last; ++k )
							next[k - j] -= v * row[k];
						load[i + j] -= v * load[i];
					}
				}
				for ( int i = n - 1; i >= 0; --i ) {
					const double* const row = matrix + stride * i;
					const int last = std::min( band, n - 1 - i );
					double v = load[i];
					for ( int j = 1; j <= last; ++j )
						v -= row[j] * load[i + j];
					rows[order[c.first + i]].p = load[i] = row[0] * v;
				}
				++factors;
				return true;
			};
			if ( !bandFactor() ) {
				const double goal = 1.e-26 * rho;
				// Diagonal scaling keeps an almost closed, fully participating
				// gate in the graph. One solve on topology/shape change only.
				const int stop = std::max( 32, int( 2 * ( c.end - c.first ) + 8 ) );
				int count = 0;
				while ( rho > goal && count < stop ) {
					double denominator = 0;
					each( [&]( int j, Row& a ) {
						double s = 0.;
						incident( j, [&]( const Link& l ) {
							const int other = l.a == j ? l.b : l.a;
							const double p = other < 0 ? 0. : rows[other].direction;
							s += l.conductance * ( a.direction - p );
						} );
						a.product = s;
						denominator += a.direction * s;
					} );
					if ( !( denominator > 0 ) )
						break;
					const double alpha = rho / denominator;
					double next = 0;
					each( [&]( int, Row& a ) {
						a.p += alpha * a.direction;
						a.residual -= alpha * a.product;
						next += a.residual * ( a.residual / a.diagonal );
					} );
					const double ratio = next / rho;
					each( [&]( int, Row& a ) { a.direction = a.residual / a.diagonal + ratio * a.direction; } );
					rho = next;
					++count;
				}
				iterations += count;
				if ( !( rho <= goal ) )
					throw std::runtime_error( "Hydraulic port projection did not converge" );
			}
			double peak = 0;
			each( [&]( int j, Row& a ) {
				incident( j, [&]( Link& l ) {
					if ( l.a != j )
						return;
					const double peer = l.b < 0 ? relative( -1 - l.b ) - c.base : rows[l.b].p;
					l.q = l.conductance * ( a.p - peer );
					peak = std::max( peak, std::abs( l.q ) );
				} );
			} );
			// Keep a single-entry dead arm at exactly zero. Resolve the
			// residual up a spanning tree, ending on one real port.
			const double noise = peak * 1.e-10;
			each( [&]( int j, Row& ) {
				incident( j, [&]( Link& l ) {
					if ( l.a == j && std::abs( l.q ) < noise )
						l.q = 0;
				} );
			} );
			// The graph used to solve pressure includes faces of zero
			// discharge. A continuity correction may use only the nonzero
			// support. Otherwise an exactly parallel channel gets a false
			// cross-current at each transverse BFS parent. Every component
			// of the remaining support needs its own real exterior root.
			flowOrder.clear();
			each( [&]( int seed, Row& root ) {
				if ( root.parent >= 0 )
					return;
				for ( int v = root.first; v >= 0; v = adjacency[v].next ) {
					const int k = adjacency[v].edge;
					const auto& l = links[k];
					if ( l.b < 0 && l.q != 0. &&
						 ( root.parent < 0 || std::abs( l.q ) > std::abs( links[root.parent].q ) ) )
						root.parent = k;
				}
				if ( root.parent < 0 )
					return;
				const auto next = flowOrder.size();
				flowOrder.push_back( seed );
				for ( size_t i = next; i < flowOrder.size(); ++i ) {
					const int j = flowOrder[i];
					for ( int v = rows[j].first; v >= 0; v = adjacency[v].next ) {
						const auto& l = links[adjacency[v].edge];
						if ( l.b < 0 || l.q == 0. )
							continue;
						const int other = j == l.a ? l.b : l.a;
						if ( rows[other].parent >= 0 )
							continue;
						rows[other].parent = adjacency[v].edge;
						flowOrder.push_back( other );
					}
				}
			} );
			each( [&]( int j, const Row& a ) {
				if ( a.parent < 0 )
					incident( j, []( Link& l ) { l.q = 0.; } );
			} );
			for ( size_t k = flowOrder.size(); k > 0; --k ) {
				const int j = flowOrder[k - 1];
				auto& parent = links[rows[j].parent];
				double sum = 0.;
				incident( j, [&]( const Link& l ) {
					if ( &l != &parent )
						sum += j == l.a ? l.q : -l.q;
				} );
				parent.q = j == parent.a ? -sum : sum;
			}
			each( [&]( int j, Row& ) {
				double sum = 0., pos = 0., neg = 0.;
				incident( j, [&]( const Link& l ) {
					const double s = j == l.a ? l.q : -l.q;
					sum += s;
					if ( s >= 0. )
						pos += s;
					else
						neg -= s;
				} );
				maxDivergence = std::max( maxDivergence, std::abs( sum ) );
				nodes[j].out = std::max( pos, neg );
			} );
		}
	}
};

struct Current {
	std::shared_ptr<const PassagePressure> network;
	std::vector<Port> forcing;
	struct Factor {
		double drive{}, cap = std::numeric_limits<double>::max(), reported{};
		double scale() const { return std::copysign( std::min( cap, std::abs( drive ) ), drive ); }
	};
	std::vector<Factor> response;
	std::vector<double> inbound;
	bool driven{}, restricted{}, reopen{};
	void load( double down ) {
		if ( !network )
			return;
		const auto& n = *network;
		restricted = reopen = false;
		// The same orientation and exact opposite phase share one
		// immutable response. Head-equal and zero-g controls inject no work.
		std::fill( inbound.begin(), inbound.end(), 0. );
		for ( size_t r = 0; r < response.size(); ++r ) {
			auto& f = response[r];
			f.cap = std::numeric_limits<double>::max();
			const auto& region = n.regions[r];
			const double amplitude = ( forcing[region.pivot].headM - forcing[region.datum].headM ) * down;
			const double work = std::abs( amplitude ) * region.span;
			f.drive =
				region.peak > 0.
					? std::copysign( std::min( std::abs( amplitude ), std::sqrt( 2. * work ) / region.peak ),
									 amplitude )
					: 0.;
		}
		for ( const auto& e : n.ports ) {
			const double q = response[e.region].drive;
			inbound[e.port] += q >= 0 ? q * e.inward : -q * e.outward;
		}
		for ( size_t i = 0; i < inbound.size(); ++i )
			inbound[i] = inbound[i] > forcing[i].supplyM3s ? forcing[i].supplyM3s / inbound[i] : 1.;
		// All rates in a connected pool scale together. Pinching only
		// an inlet would leave a fictitious interior mass source.
		for ( const auto& e : n.ports ) {
			auto& f = response[e.region];
			if ( ( f.drive > 0 && e.inward > 0. ) || ( f.drive < 0 && e.outward > 0. ) )
				f.cap = std::min( f.cap, std::abs( f.drive ) * inbound[e.port] );
		}
		driven = false;
		for ( const auto& f : response )
			driven |= f.scale() != 0.;
	}
	// Four independent unsteady faces each reserve at most 0.24 of a
	// donor. Keep a strict margin to avoid a negative tracer balance at
	// the most adverse crossing. A positive reload is rechecked at the
	// next donor boundary. Debits tighten the limit immediately.
	void limit( int node, double stockM3, double dt ) {
		const auto& n = network->nodes[node];
		if ( n.out > 0. ) {
			auto& f = response[n.region];
			const double cap = .039 * stockM3 / ( dt * n.out );
			if ( cap < std::abs( f.scale() ) )
				restricted = true;
			f.cap = std::min( f.cap, cap );
		}
	}
	double velocity( int node, int side ) const {
		const auto& n = network->nodes[node];
		return n.region < 0 ? 0. : n.velocity[side] * response[n.region].scale();
	}
	V3 mean( int node ) const {
		const auto& n = network->nodes[node];
		const auto& v = n.velocity;
		const double t = n.region < 0 ? 0. : .5 * response[n.region].scale();
		return V3{ float( t * ( v[0] + v[1] ) ), float( t * ( v[2] + v[3] ) ), 0.f };
	}
};
} // namespace orra::physics::water
