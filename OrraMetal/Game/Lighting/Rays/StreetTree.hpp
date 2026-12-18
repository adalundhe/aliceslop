#pragma once
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <span>
#include <stdexcept>
#include <vector>
#if defined( __ARM_NEON )
#include <arm_neon.h>
#endif

namespace orra::rays {

// Bound malformed imports before allocating the auxiliary structure. The
// city's window has at most 4 by 4 parcels at the two closest LODs.
inline constexpr size_t maxParcels = 16;
inline constexpr uint32_t maxTriangles = 1u << 20;

struct Geometry {
	std::span<const Vertex> vertices;
	std::span<const uint32_t> indices;

	uint32_t triangles() const { return uint32_t( indices.size() / 3 ); }
	V3 point( uint32_t i ) const { return vertices[indices[i]].p.xyz; }

	void validate() const {
		if ( indices.empty() || indices.size() % 3 || vertices.empty() )
			throw std::invalid_argument( "Street rays need indexed triangle geometry" );
		if ( indices.size() > 3 * maxTriangles || vertices.size() > 3 * maxTriangles )
			throw std::length_error( "Street ray parcel exceeds geometry budget" );
		const Vertex* vPtr = vertices.data();
		const size_t vCount = vertices.size();
#if defined( __ARM_NEON )
		const uint32x4_t expMask = vdupq_n_u32( 0x7F800000u );
		const float32x4_t zeroF = vdupq_n_f32( 0.f );
		const float32x4_t maxW = vdupq_n_f32( 65535.f );
		for ( size_t i = 0; i < vCount; ++i ) {
			const uint32_t* raw = reinterpret_cast<const uint32_t*>( vPtr + i );
			const uint32x4_t e0 = vceqq_u32( vandq_u32( vld1q_u32( raw ), expMask ), expMask );
			const uint32x4_t e1 = vceqq_u32( vandq_u32( vld1q_u32( raw + 4 ), expMask ), expMask );
			const uint32x4_t e2 = vceqq_u32( vandq_u32( vld1q_u32( raw + 8 ), expMask ), expMask );
			const uint32x4_t e3 = vceqq_u32( vandq_u32( vld1q_u32( raw + 12 ), expMask ), expMask );
			const uint32x4_t anyBad = vorrq_u32( vorrq_u32( e0, e1 ), vorrq_u32( e2, e3 ) );
			if ( vmaxvq_u32( anyBad ) != 0u || vPtr[i].p.w < 0.f || vPtr[i].p.w > 65535.f )
				throw std::invalid_argument( "Invalid street ray vertex" );
		}
		(void)zeroF;
		(void)maxW;
#else
		for ( size_t i = 0; i < vCount; ++i ) {
			const Vertex& v = vPtr[i];
			const V4 s = v.p * v.p + v.n * v.n + v.c * v.c + v.uv * v.uv;
			const float size = simd_reduce_add( s );
			if ( !std::isfinite( size ) || v.p.w < 0.f || v.p.w > 65535.f )
				throw std::invalid_argument( "Invalid street ray vertex" );
		}
#endif
		const uint32_t* iPtr = indices.data();
		const size_t iCount = indices.size();
		uint32_t maxIdx = 0u;
		size_t i = 0;
#if defined( __ARM_NEON )
		uint32x4_t vMax = vdupq_n_u32( 0u );
		for ( ; i + 4 <= iCount; i += 4 )
			vMax = vmaxq_u32( vMax, vld1q_u32( iPtr + i ) );
		maxIdx = vmaxvq_u32( vMax );
#endif
		for ( ; i < iCount; ++i )
			maxIdx = std::max( maxIdx, iPtr[i] );
		if ( maxIdx >= vCount )
			throw std::out_of_range( "Street ray index outside the vertex buffer" );
	}
};

// A single preorder without parent links, child pointers or private stacks.
// The low nibble encodes the leaf count. Zero denotes an interior node.
// The high bits index the permutation, never the renderer's index buffer.
struct Node {
	float low[3];
	uint32_t end;
	float high[3];
	uint32_t leaf;
};
static_assert( sizeof( Node ) == 32 && offsetof( Node, end ) == 12 && offsetof( Node, leaf ) == 28 );

// Built only on a missing immutable geometry page. The bins select an
// object split. Every triangle survives once in the permutation, and the
// leaf tests still read the original vertices and original primitive ID.
class StreetTree {
public:
	std::vector<Node> nodes;
	std::vector<uint32_t> primitives;
	void build( Geometry mesh, bool allowParallel = true ) {
		mesh.validate();
		const uint32_t n = mesh.triangles();
		nodes.clear();
		nodes.reserve( n + n / 2u );
		primitives.clear();
		primitives.reserve( n );
		order.resize( n );

		const Vertex* verts = mesh.vertices.data();
		const uint32_t* idx = mesh.indices.data();
		Item* outItems = order.data();
		uint32_t itemCount = 0u;
		Bounds rootBox, rootCentres;
		unsigned rootWeight = 0;
		for ( uint32_t i = 0; i < n; ++i ) {
			const V3 a = verts[idx[3 * i]].p.xyz;
			const V3 b = verts[idx[3 * i + 1]].p.xyz;
			const V3 c = verts[idx[3 * i + 2]].p.xyz;
			const V3 lo = simd_min( a, simd_min( b, c ) );
			const V3 hi = simd_max( a, simd_max( b, c ) );
			// Two halves of a planar quad often have identical boxes.
			// Group only exact box matches. Never widen a bound to pair.
			if ( itemCount > 0u ) {
				Item& last = outItems[itemCount - 1u];
				if ( last.count() == 1 && simd_equal( last.low.xyz, lo ) && simd_equal( last.high.xyz, hi ) ) {
					last.high.w = 2.f;
					++rootWeight;
					continue;
				}
			}
			outItems[itemCount++] = { simd_make_float4( lo, float( i ) ), simd_make_float4( hi, 1.f ) };
			rootBox.add( lo, hi );
			const V3 p = lo + hi;
			rootCentres.add( p, p );
			++rootWeight;
		}
		order.resize( itemCount );
		if ( allowParallel && itemCount >= 4096u && engine::core::allCoreTeam().maxThreads() > 1u ) {
			buildParallel( itemCount, rootBox, rootCentres, rootWeight );
		} else {
			split( nodes, primitives, 0u, itemCount, rootBox, rootCentres, rootWeight, 0u );
		}
	}

private:
	static constexpr unsigned bins = 12;
	static constexpr unsigned leafLimit = 4;
	static_assert( maxTriangles < 1u << 24 );
	// Use the two otherwise padded lanes for the first primitive and its
	// count. All possible indices are exact binary32 integers.
	struct Item {
		V4 low, high;
		V3 midpoint2() const { return low.xyz + high.xyz; }
		uint32_t first() const { return uint32_t( low.w ); }
		unsigned count() const { return unsigned( high.w ); }
	};
	struct Bounds {
		V3 lo = { INFINITY, INFINITY, INFINITY };
		V3 hi = { -INFINITY, -INFINITY, -INFINITY };
		void add( V3 low, V3 high ) {
			lo = simd_min( lo, low );
			hi = simd_max( hi, high );
		}
		float area() const {
			V3 s = simd_max( hi - lo, V3{} );
			return simd_dot( s, s.yzx );
		}
	};
	std::vector<Item> order;
	struct Best {
		float cost = INFINITY;
		uint32_t axis = 3, bin = 0;
	};
	struct SplitResult {
		uint32_t mid;
		Bounds leftBox, leftCentres;
		unsigned leftWeight;
		Bounds rightBox, rightCentres;
		unsigned rightWeight;
	};

	static void scanBounds( const Item* items, uint32_t lo, uint32_t hi, Bounds& box, Bounds& centres,
							unsigned& weight ) noexcept {
		box = {};
		centres = {};
		weight = 0;
		for ( uint32_t i = lo; i < hi; ++i ) {
			const Item& item = items[i];
			box.add( item.low.xyz, item.high.xyz );
			const V3 p = item.midpoint2();
			centres.add( p, p );
			weight += item.count();
		}
	}

	// Fused 3-axis single-pass SAH binning + child-bounds-accumulating partition:
	// Cuts memory passes from 5 passes -> 2 passes per BVH node (100% identical splits & order!).
	static SplitResult partitionItems( Item* items, uint32_t lo, uint32_t hi, Bounds centres, unsigned depth ) {
		const uint32_t half = lo + ( hi - lo ) / 2;
		if ( depth >= 32 ) {
			SplitResult r{};
			r.mid = half;
			scanBounds( items, lo, half, r.leftBox, r.leftCentres, r.leftWeight );
			scanBounds( items, half, hi, r.rightBox, r.rightCentres, r.rightWeight );
			return r;
		}
		const V3 extent = centres.hi - centres.lo;
		V3 scale = float( bins ) / simd_max( extent, V3{ .001f, .001f, .001f } );
		for ( unsigned i = 0; i < 3; ++i )
			if ( extent[i] < .001f )
				scale[i] = 0.f;

		const bool active0 = scale[0] != 0.f;
		const bool active1 = scale[1] != 0.f;
		const bool active2 = scale[2] != 0.f;
		if ( !active0 && !active1 && !active2 ) {
			SplitResult r{};
			r.mid = half;
			scanBounds( items, lo, half, r.leftBox, r.leftCentres, r.leftWeight );
			scanBounds( items, half, hi, r.rightBox, r.rightCentres, r.rightWeight );
			return r;
		}

		// Lazily initialize binBox only on first item per bin (avoids 1,152-byte (+Inf/-Inf) stack init per
		// interior node; binW is just 144 bytes = 9 NEON zero stores!).
		Bounds binBox[3][bins];
		uint32_t binW[3][bins] = {};
		const V3 lower = centres.lo;
		constexpr uint32_t lastBin = bins - 1;

		if ( active0 && active1 && active2 ) {
			for ( uint32_t i = lo; i < hi; ++i ) {
				const Item& item = items[i];
				const V3 loV = item.low.xyz;
				const V3 hiV = item.high.xyz;
				const V3 kF = ( loV + hiV - lower ) * scale;
				const uint32_t w = item.count();
				const uint32_t k0 = std::min( uint32_t( kF.x ), lastBin );
				const uint32_t k1 = std::min( uint32_t( kF.y ), lastBin );
				const uint32_t k2 = std::min( uint32_t( kF.z ), lastBin );
				if ( binW[0][k0] == 0u ) {
					binBox[0][k0].lo = loV;
					binBox[0][k0].hi = hiV;
				} else {
					binBox[0][k0].add( loV, hiV );
				}
				binW[0][k0] += w;
				if ( binW[1][k1] == 0u ) {
					binBox[1][k1].lo = loV;
					binBox[1][k1].hi = hiV;
				} else {
					binBox[1][k1].add( loV, hiV );
				}
				binW[1][k1] += w;
				if ( binW[2][k2] == 0u ) {
					binBox[2][k2].lo = loV;
					binBox[2][k2].hi = hiV;
				} else {
					binBox[2][k2].add( loV, hiV );
				}
				binW[2][k2] += w;
			}
		} else {
			for ( uint32_t i = lo; i < hi; ++i ) {
				const Item& item = items[i];
				const V3 loV = item.low.xyz;
				const V3 hiV = item.high.xyz;
				const V3 kF = ( loV + hiV - lower ) * scale;
				const uint32_t w = item.count();
				if ( active0 ) {
					const uint32_t k0 = std::min( uint32_t( kF.x ), lastBin );
					if ( binW[0][k0] == 0u ) {
						binBox[0][k0].lo = loV;
						binBox[0][k0].hi = hiV;
					} else {
						binBox[0][k0].add( loV, hiV );
					}
					binW[0][k0] += w;
				}
				if ( active1 ) {
					const uint32_t k1 = std::min( uint32_t( kF.y ), lastBin );
					if ( binW[1][k1] == 0u ) {
						binBox[1][k1].lo = loV;
						binBox[1][k1].hi = hiV;
					} else {
						binBox[1][k1].add( loV, hiV );
					}
					binW[1][k1] += w;
				}
				if ( active2 ) {
					const uint32_t k2 = std::min( uint32_t( kF.z ), lastBin );
					if ( binW[2][k2] == 0u ) {
						binBox[2][k2].lo = loV;
						binBox[2][k2].hi = hiV;
					} else {
						binBox[2][k2].add( loV, hiV );
					}
					binW[2][k2] += w;
				}
			}
		}

		Best best;
		const bool active[3] = { active0, active1, active2 };
		for ( unsigned d = 0; d < 3; ++d ) {
			if ( !active[d] )
				continue;
			float suffix[bins];
			Bounds second;
			unsigned right = 0;
			for ( unsigned i = bins - 1; i > 0; --i ) {
				if ( binW[d][i] ) {
					second.add( binBox[d][i].lo, binBox[d][i].hi );
					right += binW[d][i];
				}
				suffix[i] = right ? right * second.area() : INFINITY;
			}
			Bounds first;
			unsigned left = 0;
			for ( unsigned i = 0; i + 1 < bins; ++i ) {
				if ( binW[d][i] ) {
					first.add( binBox[d][i].lo, binBox[d][i].hi );
					left += binW[d][i];
				}
				if ( !left )
					continue;
				const float price = left * first.area() + suffix[i + 1];
				if ( price < best.cost )
					best = { price, d, i + 1 };
			}
		}

		if ( best.axis == 3 ) {
			SplitResult r{};
			r.mid = half;
			scanBounds( items, lo, half, r.leftBox, r.leftCentres, r.leftWeight );
			scanBounds( items, half, hi, r.rightBox, r.rightCentres, r.rightWeight );
			return r;
		}

		const unsigned ax = best.axis;
		const float axLo = lower[ax];
		const float axScale = scale[ax];
		const uint32_t splitBin = best.bin;

		// Forward in-place partition specialized by axis (eliminates dynamic SIMD lane stack spills!)
		// while accumulating child bounds (100% identical element order to std::partition).
		auto runAxis = [&]<int Ax>() {
			SplitResult r{};
			uint32_t mid = lo;
			for ( uint32_t i = lo; i < hi; ++i ) {
				const Item item = items[i];
				const V3 p = item.midpoint2();
				const float coord = ( Ax == 0 ) ? p.x : ( ( Ax == 1 ) ? p.y : p.z );
				if ( uint32_t( ( coord - axLo ) * axScale ) < splitBin ) {
					r.leftBox.add( item.low.xyz, item.high.xyz );
					r.leftCentres.add( p, p );
					r.leftWeight += item.count();
					if ( i != mid ) {
						items[i] = items[mid];
						items[mid] = item;
					}
					++mid;
				} else {
					r.rightBox.add( item.low.xyz, item.high.xyz );
					r.rightCentres.add( p, p );
					r.rightWeight += item.count();
				}
			}
			r.mid = mid;
			return r;
		};
		SplitResult r = ( ax == 0u ) ? runAxis.template operator()<0>()
									 : ( ( ax == 1u ) ? runAxis.template operator()<1>()
													  : runAxis.template operator()<2>() );

		if ( r.mid == lo || r.mid == hi ) {
			r.mid = half;
			scanBounds( items, lo, half, r.leftBox, r.leftCentres, r.leftWeight );
			scanBounds( items, half, hi, r.rightBox, r.rightCentres, r.rightWeight );
			return r;
		}
		return r;
	}

	static void splitItems( Item* items, std::vector<Node>& outNodes, std::vector<uint32_t>& outPrims,
							uint32_t lo, uint32_t hi, Bounds box, Bounds centres, unsigned weight,
							unsigned depth ) {
		const auto index = uint32_t( outNodes.size() );
		outNodes.emplace_back();
		uint32_t leaf = 0;
		if ( weight <= leafLimit ) {
			leaf = ( uint32_t( outPrims.size() ) << 4 ) | weight;
			for ( uint32_t i = lo; i < hi; ++i ) {
				const auto& item = items[i];
				for ( unsigned k = 0; k < item.count(); ++k )
					outPrims.push_back( item.first() + k );
			}
		} else {
			const SplitResult s = partitionItems( items, lo, hi, centres, depth );
			splitItems( items, outNodes, outPrims, lo, s.mid, s.leftBox, s.leftCentres, s.leftWeight,
						depth + 1 );
			splitItems( items, outNodes, outPrims, s.mid, hi, s.rightBox, s.rightCentres, s.rightWeight,
						depth + 1 );
		}
		const V3 a = box.lo - .01f, b = box.hi + .01f;
		outNodes[index] = { { a.x, a.y, a.z }, uint32_t( outNodes.size() ), { b.x, b.y, b.z }, leaf };
	}

	void split( std::vector<Node>& outNodes, std::vector<uint32_t>& outPrims, uint32_t lo, uint32_t hi,
				Bounds box, Bounds centres, unsigned weight, unsigned depth ) {
		splitItems( order.data(), outNodes, outPrims, lo, hi, box, centres, weight, depth );
	}

	// Top-level parallel subtree decomposition across all 18 cores (100% bit-exact preorder!).
	struct TopEntry {
		bool isSubtree = false;
		uint32_t subIdx = 0;
		uint32_t leftEntry = 0;
		uint32_t rightEntry = 0;
		Bounds box{};
	};
	struct SubTask {
		uint32_t lo = 0, hi = 0;
		Bounds box{}, centres{};
		unsigned weight = 0, depth = 0;
	};
	struct SubOutput {
		std::vector<Node> nodes;
		std::vector<uint32_t> prims;
	};

	static uint32_t buildTopTreeItems( Item* items, uint32_t lo, uint32_t hi, Bounds box, Bounds centres,
									   unsigned weight, unsigned depth, unsigned maxTopDepth,
									   std::vector<TopEntry>& entries, std::vector<SubTask>& tasks ) {
		const uint32_t id = uint32_t( entries.size() );
		entries.emplace_back();
		entries[id].box = box;
		if ( weight <= leafLimit || depth >= maxTopDepth || ( hi - lo ) < 512u ) {
			entries[id].isSubtree = true;
			entries[id].subIdx = uint32_t( tasks.size() );
			tasks.push_back( { lo, hi, box, centres, weight, depth } );
			return id;
		}
		const SplitResult s = partitionItems( items, lo, hi, centres, depth );
		const uint32_t l = buildTopTreeItems( items, lo, s.mid, s.leftBox, s.leftCentres, s.leftWeight,
											  depth + 1, maxTopDepth, entries, tasks );
		const uint32_t r = buildTopTreeItems( items, s.mid, hi, s.rightBox, s.rightCentres, s.rightWeight,
											  depth + 1, maxTopDepth, entries, tasks );
		entries[id].leftEntry = l;
		entries[id].rightEntry = r;
		return id;
	}

	void buildParallel( uint32_t itemCount, Bounds rootBox, Bounds rootCentres, unsigned rootWeight ) {
		std::vector<TopEntry> entries;
		std::vector<SubTask> tasks;
		entries.reserve( 128 );
		tasks.reserve( 64 );
		// Depth 5 yields up to 32 balanced independent subtrees for 18 cores (Super + Perf).
		buildTopTreeItems( order.data(), 0u, itemCount, rootBox, rootCentres, rootWeight, 0u, 5u, entries,
						   tasks );

		std::vector<SubOutput> subOutputs( tasks.size() );
		engine::core::allCoreTeam().parallelForDeterministic( tasks.size(), [&]( size_t t ) {
			const SubTask& task = tasks[t];
			auto& out = subOutputs[t];
			out.nodes.reserve( task.weight + task.weight / 2u );
			out.prims.reserve( task.weight );
			splitItems( order.data(), out.nodes, out.prims, task.lo, task.hi, task.box, task.centres,
						task.weight, task.depth );
		} );

		size_t totalNodes = entries.size() - tasks.size();
		size_t totalPrims = 0;
		for ( const auto& s : subOutputs ) {
			totalNodes += s.nodes.size();
			totalPrims += s.prims.size();
		}
		nodes.resize( totalNodes );
		primitives.resize( totalPrims );
		uint32_t nc = 0u, pc = 0u;
		stitchDirect( 0u, entries, subOutputs, nodes.data(), primitives.data(), nc, pc );
	}

public:
	// Unified multi-parcel flat-subtree parallel build API:
	// Eliminates single-parcel LOD-0 straggler tails by exposing every parcel's independent
	// subtrees to a single 18-core dynamic work-stealing wave, then stitching directly into
	// the destination GPU buffer with zero intermediate vector copies!
	struct Staged {
		std::vector<Item> order;
		std::vector<TopEntry> entries;
		std::vector<SubTask> tasks;
		std::vector<SubOutput> outputs;
	};

	static void stageParcel( Geometry mesh, Staged& st, unsigned maxTopDepth = 4u ) {
		mesh.validate();
		const uint32_t n = mesh.triangles();
		st.order.resize( n );
		const Vertex* verts = mesh.vertices.data();
		const uint32_t* idx = mesh.indices.data();
		Item* outItems = st.order.data();
		uint32_t itemCount = 0u;
		Bounds rootBox, rootCentres;
		unsigned rootWeight = 0;
		for ( uint32_t i = 0; i < n; ++i ) {
			const V3 a = verts[idx[3 * i]].p.xyz;
			const V3 b = verts[idx[3 * i + 1]].p.xyz;
			const V3 c = verts[idx[3 * i + 2]].p.xyz;
			const V3 lo = simd_min( a, simd_min( b, c ) );
			const V3 hi = simd_max( a, simd_max( b, c ) );
			if ( itemCount > 0u ) {
				Item& last = outItems[itemCount - 1u];
				if ( last.count() == 1 && simd_equal( last.low.xyz, lo ) && simd_equal( last.high.xyz, hi ) ) {
					last.high.w = 2.f;
					++rootWeight;
					continue;
				}
			}
			outItems[itemCount++] = { simd_make_float4( lo, float( i ) ), simd_make_float4( hi, 1.f ) };
			rootBox.add( lo, hi );
			const V3 p = lo + hi;
			rootCentres.add( p, p );
			++rootWeight;
		}
		st.order.resize( itemCount );
		st.entries.clear();
		st.tasks.clear();
		st.entries.reserve( 64 );
		st.tasks.reserve( 32 );
		const unsigned depthCap = ( itemCount >= 4096u ) ? maxTopDepth : 0u;
		buildTopTreeItems( st.order.data(), 0u, itemCount, rootBox, rootCentres, rootWeight, 0u, depthCap,
						   st.entries, st.tasks );
		st.outputs.resize( st.tasks.size() );
	}

	// Execute one staged subtree [task.lo, task.hi) in-place on disjoint slice of st.order!
	static void runStagedSubtree( Staged& st, size_t subIdx ) {
		const SubTask& task = st.tasks[subIdx];
		auto& out = st.outputs[subIdx];
		out.nodes.clear();
		out.prims.clear();
		out.nodes.reserve( task.weight + task.weight / 2u );
		out.prims.reserve( task.weight );
		splitItems( st.order.data(), out.nodes, out.prims, task.lo, task.hi, task.box, task.centres,
					task.weight, task.depth );
	}

	static std::pair<size_t, size_t> stagedCounts( const Staged& st ) noexcept {
		size_t totalNodes = st.entries.size() - st.tasks.size();
		size_t totalPrims = 0;
		for ( const auto& s : st.outputs ) {
			totalNodes += s.nodes.size();
			totalPrims += s.prims.size();
		}
		return { totalNodes, totalPrims };
	}

	static void stitchDirect( uint32_t entryId, const std::vector<TopEntry>& entries,
							  const std::vector<SubOutput>& subOutputs, Node* dstNodes, uint32_t* dstPrims,
							  uint32_t& nodeCursor, uint32_t& primCursor ) noexcept {
		const TopEntry& e = entries[entryId];
		if ( e.isSubtree ) {
			const SubOutput& sub = subOutputs[e.subIdx];
			const uint32_t nodeBase = nodeCursor;
			const uint32_t primBase = primCursor;
			const size_t nNodes = sub.nodes.size();
			const Node* srcNodes = sub.nodes.data();
			for ( size_t i = 0; i < nNodes; ++i ) {
				Node nd = srcNodes[i];
				nd.end += nodeBase;
				if ( nd.leaf )
					nd.leaf += ( primBase << 4 );
				dstNodes[nodeBase + i] = nd;
			}
			nodeCursor += uint32_t( nNodes );
			const size_t nPrims = sub.prims.size();
			if ( nPrims )
				std::memcpy( dstPrims + primBase, sub.prims.data(), nPrims * sizeof( uint32_t ) );
			primCursor += uint32_t( nPrims );
			return;
		}
		const uint32_t idx = nodeCursor++;
		stitchDirect( e.leftEntry, entries, subOutputs, dstNodes, dstPrims, nodeCursor, primCursor );
		stitchDirect( e.rightEntry, entries, subOutputs, dstNodes, dstPrims, nodeCursor, primCursor );
		const V3 a = e.box.lo - .01f, b = e.box.hi + .01f;
		dstNodes[idx] = { { a.x, a.y, a.z }, nodeCursor, { b.x, b.y, b.z }, 0u };
	}
};

} // namespace orra::rays
