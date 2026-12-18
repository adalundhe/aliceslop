#pragma once
#include "Game/Combat/ReceivingSkin.hpp"
#include "Game/Combat/FaceSweep.hpp"
#include "Game/Combat/MaterialSeat.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Combat/SeparatingAxis.hpp"
#include <atomic>
#include <bit>

namespace orra::combat {
// Static topology and an independently addressable moving part. No draw
// buffer is retained. A face names a submitted section-relative corner.
struct StrikingSkin {
	struct Face {
		uint32_t v[3], first;
		uint8_t site = 0;
	};
	std::vector<Vertex> points;
	std::vector<Face> faces;
	SurfaceIndex index;
	size_t size() const { return points.size(); }
	V3 bind( uint32_t i ) const { return points.at( i ).p.xyz; }
	uint8_t site( uint32_t ) const { return 0; }
};
struct SurfacePair {
	FaceHit hit{};
	uint32_t sending = 0, receiving = 0;
	uint32_t sourceCorner = UINT32_MAX, targetCorner = UINT32_MAX;
	uint8_t site = UINT8_MAX;
	bool arrived() const { return hit.fraction <= 1; }
	bool earlier( const SurfacePair& other ) const {
		if ( hit.fraction != other.hit.fraction )
			return hit.fraction < other.hit.fraction;
		if ( site != other.site )
			return site < other.site;
		return sourceCorner == other.sourceCorner ? targetCorner < other.targetCorner
												  : sourceCorner < other.sourceCorner;
	}
};
struct ContactWindow {
	V3 low, high;
	void add( V3 point ) {
		low = simd_min( low, point );
		high = simd_max( high, point );
	}
	void add( const ContactWindow& box ) {
		low = simd_min( low, box.low );
		high = simd_max( high, box.high );
	}
};
struct MovingBounds {
	ContactWindow from, to;
	explicit MovingBounds( const VertexMotion& v ) : from{ v.from, v.from }, to{ v.to, v.to } {}
	MovingBounds() = default;
	void add( const VertexMotion& v ) {
		from.add( v.from );
		to.add( v.to );
	}
	void add( const MovingBounds& other ) {
		from.add( other.from );
		to.add( other.to );
	}

	// The chord of endpoint minima is below the minimum of moving
	// vertices. The chord of endpoint maxima is above their maximum.
	// Reject an interval only when the two envelopes cannot meet.
	float earliest( const MovingBounds& b, float through ) const {
		auto side = []( V3 a, V3 z, float& begin, float& end ) {
			if ( simd_any( ( a < 0.f ) & ( z < 0.f ) ) )
				return false;
			for ( int k = 0; k < 3; ++k ) {
				if ( a[k] < 0.f )
					begin = std::max( begin, a[k] / ( a[k] - z[k] ) );
				else if ( z[k] < 0.f )
					end = std::min( end, a[k] / ( a[k] - z[k] ) );
			}
			// Time roundoff here can admit extra pairs, never award one.
			return begin <= end + 4.f * std::numeric_limits<float>::epsilon();
		};
		float start = 0.f;
		if ( !side( from.high - b.from.low, to.high - b.to.low, start, through ) ||
			 !side( b.from.high - from.low, b.to.high - to.low, start, through ) )
			return 2.f;
		return std::max( 0.f, start - 8.f * std::numeric_limits<float>::epsilon() );
	}
	bool overlaps( const MovingBounds& b, float through ) const { return earliest( b, through ) <= through; }
};
// Reuse one worker scratch set across encounters. Geometry and topology are
// immutable. Every query writes its own pose and bounds for the active
// subtrees only. Segments from the previous call have no authority here.
struct SurfaceSweep {
	// Bound the frontier by stopping subdivision, never by discarding a pair.
	// A worker can finish any pair of subtrees, including both full roots.
	struct Packet {
		uint32_t source, target;
		float earliest;
	};
	static constexpr size_t workers = 64, budget = 4096;
	static constexpr uint32_t grain = 48;
	static_assert( std::atomic<float>::is_always_lock_free );
	struct Room {
		size_t vertices = 0, nodes = 0, groups = 0;
		void include( const auto& skin ) {
			vertices = std::max( vertices, skin.size() );
			nodes = std::max( nodes, skin.index.nodes.size() );
			groups = std::max( groups, skin.index.clusters.size() );
		}
	};
	struct Workspace {
		std::vector<VertexMotion> points;
		std::vector<MovingBounds> boxes;
		std::vector<uint32_t> selected, unique, seen;
		std::vector<uint8_t> live;
		uint32_t run = 0;
		Room space() const { return { points.size(), boxes.size(), live.size() }; }
		void bind( Room r ) {
			points.resize( r.vertices );
			boxes.resize( r.nodes );
			seen.resize( r.vertices );
			live.resize( r.groups );
			unique.reserve( r.vertices );
			selected.reserve( r.groups );
		}
		bool ready( Room r ) const {
			return points.size() >= r.vertices && boxes.size() >= r.nodes && live.size() >= r.groups &&
				   unique.capacity() >= r.vertices && selected.capacity() >= r.groups;
		}
		void parent( const SurfaceIndex& index, uint32_t node ) {
			boxes[node] = boxes[node + 1];
			boxes[node].add( boxes[index.nodes[node + 1].after] );
		}
		void join( const SurfaceIndex& index ) {
			for ( auto j = index.branches.rbegin(); j != index.branches.rend(); ++j )
				parent( index, *j );
		}
		void begin( const SurfaceIndex& index, const auto& estimate, uint32_t mask = UINT32_MAX ) {
			selected.clear();
			unique.clear();
			if ( ++run == 0 ) {
				std::fill( seen.begin(), seen.end(), 0u );
				run = 1;
			}
			if ( !jobs::parallelFor( index.clusters.size(), 32, [&]( size_t id ) {
					 live[id] = 0;
					 const auto& group = index.clusters[id];
					 if ( mask & ( 1u << group.site ) )
						 boxes[group.top] = estimate( group );
				 } ) )
				throw std::logic_error( "Interrupted swept bounds" );
			join( index );
		}
		void mark( const SurfaceIndex& index, uint32_t key ) {
			if ( live[key] )
				return;
			live[key] = 1;
			selected.push_back( key );
			const auto& g = index.clusters[key];
			for ( uint32_t i = g.first; i < g.first + g.count; ++i ) {
				const auto k = index.keys[i];
				if ( seen[k] != run ) {
					seen[k] = run;
					unique.push_back( k );
				}
			}
		}
		MovingBounds triangle( const auto& f ) const {
			MovingBounds box( points[f.v[0]] );
			box.add( points[f.v[1]] );
			box.add( points[f.v[2]] );
			return box;
		}
		// Each referenced point has one writer even along a seam. Every
		// marked cluster is a disjoint subtree. Parents join after both
		// children have completed, never by racing min or max reductions.
		void refit( const auto& skin, const auto& project ) {
			if ( !jobs::parallelFor( unique.size(), 256, [&]( size_t i ) {
					 const auto v = unique[i];
					 points[v] = project( v );
				 } ) )
				throw std::logic_error( "Cancelled material pose" );
			const auto& index = skin.index;
			if ( !jobs::parallelFor( selected.size(), 1, [&]( size_t i ) {
					 const uint32_t top = index.clusters[selected[i]].top;
					 for ( uint32_t k = index.nodes[top].after; k > top; ) {
						 const auto& node = index.nodes[--k];
						 if ( !node.leaf() ) {
							 parent( index, k );
							 continue;
						 }
						 auto& box = boxes[k];
						 box = triangle( skin.faces[node.first] );
						 for ( uint32_t j = node.first + 1; j < node.first + node.count; ++j )
							 for ( uint32_t v : skin.faces[j].v )
								 box.add( points[v] );
					 }
				 } ) )
				throw std::logic_error( "Cancelled material refit" );
			join( index );
		}
		FaceMotion pose( const auto& face ) const {
			FaceMotion out;
			for ( int j = 0; j < 3; ++j ) {
				const auto& v = points[face.v[j]];
				out.from[j] = v.from;
				out.to[j] = v.to;
			}
			return out;
		}
	};
	// The tree is immutable. A snapshot needs the same capacity and a
	// private workspace, never a copy of the last search's temporary pose.
	SurfaceSweep() = default;
	SurfaceSweep( SurfaceSweep&& ) = default;
	SurfaceSweep& operator=( SurfaceSweep&& ) = default;
	SurfaceSweep( const SurfaceSweep& source ) { *this = source; }
	SurfaceSweep& operator=( const SurfaceSweep& source ) {
		if ( this != &source ) {
			sender.bind( source.sender.space() );
			target.bind( source.target.space() );
			sender.unique.clear();
			target.unique.clear();
			if ( !source.replies.empty() ) {
				replies.resize( workers );
				packets.reserve( budget );
			}
		}
		return *this;
	}
	void bind( Room required, const auto& recipient ) {
		Room targetRoom;
		targetRoom.include( recipient );
		sender.bind( required );
		target.bind( targetRoom );
		packets.reserve( budget );
		replies.resize( workers );
	}
	bool ready( Room required, const auto& recipient ) const {
		Room targetRoom;
		targetRoom.include( recipient );
		return sender.ready( required ) && target.ready( targetRoom ) && packets.capacity() >= budget &&
			   replies.size() >= workers;
	}
	FaceMotion sourcePose( const StrikingSkin::Face& f ) const { return sender.pose( f ); }
	FaceMotion targetPose( const auto& f ) const { return target.pose( f ); }
	size_t sourceCount() const { return sender.unique.size(); }
	size_t targetCount() const { return target.unique.size(); }

	// Probe every pair of intersecting endpoint envelopes. No measured
	// cell size, equipment radius or hand centre can discard a loaded face.
	SurfacePair first( const StrikingSkin& skin, const auto& body, float since, float through,
					   const auto& sendBounds, const auto& receiveBounds, const auto& project,
					   const auto& receive, const auto& eligible, const V3* normal = nullptr,
					   float extent = 0.f, uint32_t mask = UINT32_MAX ) {
		const float limit = std::min( 1.f, through );
		if ( !( limit > since && since >= 0.f ) )
			return {};
		Room required;
		required.include( skin );
		if ( !ready( required, body ) )
			throw std::logic_error( "Unbound surface interval" );
		const auto& s = skin.index;
		const auto& t = body.index;
		sender.begin( s, sendBounds );
		target.begin( t, receiveBounds, mask );
		// A pair frontier identifies the only vertices that may need an
		// exact pose. The internal bounds are unions in the same local frame.
		auto visit = [&]( auto&& self, uint32_t a, uint32_t b ) -> void {
			if ( !sender.boxes[a].overlaps( target.boxes[b], limit ) )
				return;
			const auto& f = s.nodes[a];
			const auto& g = t.nodes[b];
			if ( f.count > SurfaceIndex::capacity && f.count >= g.count ) {
				self( self, a + 1, b );
				self( self, s.nodes[a + 1].after, b );
			} else if ( g.count > SurfaceIndex::capacity ) {
				self( self, a, b + 1 );
				self( self, a, t.nodes[b + 1].after );
			} else {
				sender.mark( s, f.group );
				target.mark( t, g.group );
			}
		};
		const auto& from = s.regions[0];
		for ( uint32_t site = 0; site < t.regions.size(); ++site ) {
			const auto& r = t.regions[site];
			if ( r.count && ( mask & ( 1u << site ) ) )
				visit( visit, from.top, r.top );
		}
		if ( sender.selected.empty() )
			return {};
		sender.refit( skin, [&]( uint32_t id ) { return project( skin.points[id] ); } );
		target.refit( body, receive );
		// Revisit only the refitted subtrees. Estimated bounds above an
		// unselected cluster may overlap, but its leaves are still stale.
		auto entry = [&]( uint32_t a, uint32_t b, float stop ) {
			const uint32_t source = s.nodes[a].group, receiver = t.nodes[b].group;
			if ( ( source != UINT32_MAX && !sender.live[source] ) ||
				 ( receiver != UINT32_MAX && !target.live[receiver] ) )
				return 2.f;
			return sender.boxes[a].earliest( target.boxes[b], stop );
		};
		auto children = [&]( const Packet& parent, float until ) {
			auto a = parent.source, b = parent.target;
			std::array<Packet, 2> p;
			if ( s.nodes[a].count >= t.nodes[b].count ) {
				p = { Packet{ a + 1, b, 0.f }, Packet{ s.nodes[a + 1].after, b, 0.f } };
			} else {
				p = { Packet{ a, b + 1, 0.f }, Packet{ a, t.nodes[b + 1].after, 0.f } };
			}
			for ( auto& x : p )
				x.earliest = entry( x.source, x.target, until );
			if ( p[1].earliest < p[0].earliest )
				std::swap( p[0], p[1] );
			return p;
		};
		packets.clear();
		const auto schedule = [&]( auto&& self, const Packet& p, size_t room ) -> void {
			if ( p.earliest > limit )
				return;
			if ( packets.size() + 1 >= room ||
				 ( s.nodes[p.source].count <= grain && t.nodes[p.target].count <= grain ) ) {
				packets.push_back( p );
				return;
			}
			const auto parts = children( p, limit );
			self( self, parts[0], room - 1 );
			self( self, parts[1], room );
		};
		static_assert( budget > anatomy::Count );
		for ( uint32_t site = 0; site < t.regions.size(); ++site ) {
			const auto& r = t.regions[site];
			if ( r.count && ( mask & ( 1u << site ) ) )
				schedule( schedule, Packet{ from.top, r.top, entry( from.top, r.top, limit ) },
						  budget - t.regions.size() + site + 1 );
		}
		if ( packets.empty() )
			return {};
		std::sort( packets.begin(), packets.end(),
				   []( const Packet& a, const Packet& b ) { return a.earliest < b.earliest; } );
		// This deadline is only a hint. No mutable face data is shared and
		// no answer is published through it. A stale read costs extra tests.
		std::atomic<float> boundary{ limit };
		const size_t lanes = std::min( workers, packets.size() );
		if ( !jobs::parallelFor( lanes, 1, [&]( size_t lane ) {
				 float stop = limit;
				 SurfacePair best{};
				 auto narrow = [&]( auto&& self, const Packet& p ) -> void {
					 if ( p.earliest > stop )
						 return;
					 const auto a = p.source, b = p.target;
					 const auto& f = s.nodes[a];
					 const auto& g = t.nodes[b];
					 if ( !f.leaf() || !g.leaf() ) {
						 const auto parts = children( p, stop );
						 self( self, parts[0] );
						 self( self, parts[1] );
						 return;
					 }
					 stop = std::min( stop, boundary.load( std::memory_order_relaxed ) );
					 if ( p.earliest > stop )
						 return;
					 for ( uint32_t k = f.first; k < f.first + f.count; ++k ) {
						 const auto& face = skin.faces[k];
						 const auto box = sender.triangle( face );
						 if ( !box.overlaps( target.boxes[b], stop ) || !eligible( face ) )
							 continue;
						 auto x = sender.pose( face );
						 if ( since > 0.f )
							 clip( x, since );
						 for ( uint32_t j = g.first; j < g.first + g.count; ++j ) {
							 const auto& other = body.faces[j];
							 if ( !box.overlaps( target.triangle( other ), stop ) )
								 continue;
							 auto y = target.pose( other );
							 if ( since > 0.f )
								 clip( y, since );
							 const float span = 1.f - since;
							 const float deadline = since > 0.f ? ( stop - since ) / span : stop;
							 if ( !normal && !canMeet( x, y, deadline ) )
								 continue;
							 auto hit =
								 normal ? support( x, y, *normal, extent ) : closingFaceEntry( x, y, deadline );
							 if ( hit.fraction > 1.f )
								 continue;
							 if ( since > 0.f )
								 hit.fraction = std::fma( span, hit.fraction, since );
							 if ( hit.fraction > stop )
								 continue;
							 const SurfacePair pair{ hit, k, j, face.first, other.first, other.site };
							 if ( pair.earlier( best ) ) {
								 best = pair;
								 stop = std::min( stop, face_sweep::tiedThrough( hit.fraction, limit ) );
								 auto shared = boundary.load( std::memory_order_relaxed );
								 while ( stop < shared && !boundary.compare_exchange_weak(
															  shared, stop, std::memory_order_relaxed ) ) {
								 }
								 stop = std::min( stop, shared );
							 }
						 }
					 }
				 };
				 for ( size_t i = lane; i < packets.size(); i += lanes ) {
					 stop = std::min( stop, boundary.load( std::memory_order_relaxed ) );
					 if ( packets[i].earliest > stop )
						 break;
					 narrow( narrow, packets[i] );
				 }
				 replies[lane] = best;
			 } ) )
			throw std::logic_error( "Interrupted surface sweep" );
		SurfacePair best{};
		for ( size_t i = 0; i < lanes; ++i )
			if ( replies[i].earlier( best ) )
				best = replies[i];
		return best;
	}

private:
	// Correction is measured back from the unconstrained pose. The
	// earliest interval entry is the deepest projected material pair.
	// The actor impulse has already been consumed at the true crossing.
	static FaceHit support( const FaceMotion& a, const FaceMotion& b, V3 n, float extent ) {
		const MaterialSeat::Face source{ { a.to[0], a.to[1], a.to[2] } },
			target{ { b.to[0], b.to[1], b.to[2] } };
		const auto overlap = MaterialSeat::project( source, target, n );
		if ( !( extent > 0.f && overlap.depth >= 0.f && overlap.depth <= extent ) )
			return {};
		return { 1.f - overlap.depth / extent, overlap.source, overlap.target, n };
	}
	static void clip( FaceMotion& f, float lower ) {
		for ( int i = 0; i < 3; ++i )
			f.from[i] = f.from[i] + lower * ( f.to[i] - f.from[i] );
	}
	Workspace sender, target;
	std::vector<Packet> packets;
	std::vector<SurfacePair> replies;
};
} // namespace orra::combat
