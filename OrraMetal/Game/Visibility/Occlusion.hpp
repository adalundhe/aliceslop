#pragma once
#include "Game/Runtime/Visibility.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <stdexcept>
namespace orra {
// A panel must be a closed, opaque rectangle in the actual submitted
// mesh. These are hints. Missing or unrecognised geometry stays visible.
class VisibilityPanels {
	struct Panel {
		float d, u0, u1, v0, v1;
		unsigned k;
		float area() const { return ( u1 - u0 ) * ( v1 - v0 ); }
	};
	static constexpr unsigned capacity = 64;
	struct Page {
		std::array<Panel, capacity> panels;
		unsigned n = 0;
		// Keep only the largest candidates on each immutable page.
		void add( Panel p ) {
			auto first = panels.begin();
			constexpr auto smaller = []( const Panel& a, const Panel& b ) { return a.area() > b.area(); };
			if ( n == capacity ) {
				if ( p.area() <= first->area() )
					return;
				std::pop_heap( first, first + n, smaller );
				--n;
			}
			panels[n++] = p;
			std::push_heap( first, first + n, smaller );
		}
	};
	std::shared_ptr<const Page> page;
	friend class OccludedView;

public:
	size_t bytes() const { return page ? sizeof( Page ) : 0; }
	unsigned size() const { return page ? page->n : 0; }
	template <class Opaque> static VisibilityPanels compile( const Mesh& mesh, Opaque opaque ) {
		if ( mesh.indices.size() % 3 )
			throw std::invalid_argument( "Incomplete panel mesh" );
		VisibilityPanels result;
		Page out{};
		const auto& idx = mesh.indices;
		const Vertex* verts = mesh.vertices.data();
		const size_t vCount = mesh.vertices.size();
		const size_t nIdx = idx.size();
		for ( size_t i = 0; i + 5 < nIdx; i += 3 ) {
			if ( idx[i] != idx[i + 3] || idx[i + 2] != idx[i + 4] )
				continue;
			const uint32_t i0 = idx[i], i1 = idx[i + 1], i2 = idx[i + 2], i5 = idx[i + 5];
			if ( i0 >= vCount || i1 >= vCount || i2 >= vCount || i5 >= vCount )
				throw std::out_of_range( "Panel index outside vertex buffer" );
			const auto& va = verts[i0];
			const auto& vb = verts[i1];
			const auto& vc = verts[i2];
			const auto& vd = verts[i5];
			i += 3;
			const V4 a = va.p, b = vb.p, c = vc.p, d = vd.p;
			if ( a.w != b.w || a.w != c.w || a.w != d.w )
				continue;
			const V3 lo = simd_min( a.xyz, c.xyz ), hi = simd_max( a.xyz, c.xyz ), size = hi - lo;
			if ( simd_reduce_max( size ) < 200.f )
				continue;
			const unsigned k = size.x == 0.f ? 0 : size.y == 0.f ? 1 : 2;
			const unsigned u = ( k + 1 ) % 3, v = ( k + 2 ) % 3;
			if ( size[k] != 0 || size[u] * size[v] < 40000.f || std::min( size[u], size[v] ) < 50.f ||
				 !std::isfinite( simd_reduce_add( a + b + c + d ) ) || b[k] != a[k] || d[k] != a[k] )
				continue;
			const bool one = b[u] == a[u] && b[v] == c[v] && d[u] == c[u] && d[v] == a[v];
			const bool two = b[u] == c[u] && b[v] == a[v] && d[u] == a[u] && d[v] == c[v];
			if ( ( one || two ) && opaque( va ) && opaque( vb ) && opaque( vc ) && opaque( vd ) )
				out.add( { a[k], lo[u], hi[u], lo[v], hi[v], k } );
		}
		if ( out.n )
			result.page = std::make_shared<const Page>( out );
		return result;
	}
};

// Camera only. A portal, projected light, moving actor or occluder from
// an earlier frame cannot stand in for an opaque surface in this view.
class OccludedView {
	static constexpr unsigned maxPanels = 8;
	struct Cone {
		V4 slope;
		unsigned k;
		float sign, front, score;
		bool contains( V3 a, V3 b ) const {
			const float z0 = sign > 0 ? a[k] : -b[k], z1 = sign > 0 ? b[k] : -a[k];
			if ( !( z0 > front ) )
				return false;
			const V4 extent = k == 0   ? V4{ a.y, -b.y, a.z, -b.z }
							  : k == 1 ? V4{ a.z, -b.z, a.x, -b.x }
									   : V4{ a.x, -b.x, a.y, -b.y };
			// The four signed inequalities are linear in the relative point.
			// Each must hold at both depth endpoints for the entire box.
			return simd_all( extent > simd_max( slope * z0, slope * z1 ) );
		}
	};
	Visibility view;
	V3 eye;
	float nearRadius = 0.f, angle = 0.f;
	std::array<Cone, maxPanels> panels{};
	unsigned count = 0;

public:
	OccludedView( M4 staticClip, V3 position, V2 pixels, float nearCm ) : view( staticClip ), eye( position ) {
		// Accept only centred perspective cameras with a matching eye and
		// a radial margin that contains the full near rectangle.
		const auto m = simd_transpose( staticClip );
		const V3 x = m.columns[0].xyz, y = m.columns[1].xyz, z = m.columns[2].xyz, f = m.columns[3].xyz;
		const V2 focal = { simd_length( x ), simd_length( y ) };
		const float q = simd_dot( z, f );
		const V4 centre = simd_mul( staticClip, simd_make_float4( eye, 1.f ) );
		if ( !simd_all( focal > .1f ) || !simd_all( pixels >= 16.f ) || !( nearCm >= 1.f ) ||
			 !std::isfinite( simd_reduce_add( centre ) + simd_reduce_add( focal + pixels ) + nearCm ) ||
			 std::abs( simd_length_squared( f ) - 1.f ) > .0001f ||
			 simd_reduce_max( simd_abs( centre.xyw ) ) > .05f || std::abs( simd_dot( f, x ) ) > .0001f ||
			 std::abs( simd_dot( f, y ) ) > .0001f || std::abs( simd_dot( x, y ) ) > .0001f || !( q <= 0.f ) ||
			 simd_length( simd_cross( z, f ) ) > .00001f || std::abs( centre.z - nearCm * ( 1.f - q ) ) > .05f )
			return;
		nearRadius = nearCm * std::sqrt( 1.f + simd_length_squared( 1.f / focal ) ) + 2.f;
		angle = 2.f * simd_length( 1.f / ( focal * pixels ) );
	}
	const Visibility& frustum() const { return view; }
	unsigned size() const { return count; }
	void consider( const VisibilityPanels& hints, V3 shift ) {
		if ( !hints.page || !nearRadius )
			return;
		const V3 offset = shift - eye;
		if ( !std::isfinite( simd_reduce_add( offset ) ) )
			return;
		for ( unsigned i = 0; i < hints.page->n; ++i ) {
			const auto& p = hints.page->panels[i];
			const int k = p.k, u = ( k + 1 ) % 3, v = ( k + 2 ) % 3;
			const float z = p.d + offset[k], d = std::abs( z );
			if ( d <= nearRadius || d > 8000.f )
				continue;
			V3 a{}, b{};
			a[k] = b[k] = z;
			a[u] = p.u0 + offset[u];
			b[u] = p.u1 + offset[u];
			a[v] = p.v0 + offset[v];
			b[v] = p.v1 + offset[v];
			const float min2 = simd_length_squared( simd_max( V3{}, simd_max( a, -b ) ) );
			if ( min2 > 64000000.f )
				continue;
			// Rank by the sine span of each angular interval. This
			// estimate only selects candidates. It cannot hide a box.
			const auto sine = [d]( float x ) { return x / std::sqrt( x * x + d * d ); };
			const float score = ( sine( b[u] ) - sine( a[u] ) ) * ( sine( b[v] ) - sine( a[v] ) );
			if ( count == maxPanels && score <= panels.back().score )
				continue;
			if ( !view.intersects( a + eye, b + eye ) )
				continue;
			// A one-pixel change of the incident direction moves the
			// intersection at most angle*R²/(d-angle*R) on this panel.
			const float far2 = simd_length_squared( simd_max( simd_abs( a ), simd_abs( b ) ) );
			const float denom = d - angle * std::sqrt( far2 );
			if ( denom <= 0 )
				continue;
			const float trim = 1.f + angle * far2 / denom;
			if ( b[u] - a[u] <= 2.f * trim || b[v] - a[v] <= 2.f * trim )
				continue;
			const V4 slope = ( V4{ a[u], -b[u], a[v], -b[v] } + trim ) / d;
			Cone candidate{ slope, p.k, z > 0 ? 1.f : -1.f, d + trim, score };
			unsigned j = count < maxPanels ? count++ : count - 1;
			while ( j && panels[j - 1].score < score ) {
				panels[j] = panels[j - 1];
				--j;
			}
			panels[j] = candidate;
		}
	}
	bool intersects( V3 lo, V3 hi ) const {
		if ( !simd_all( hi >= lo ) )
			return true;
		if ( !view.intersects( lo, hi ) )
			return false;
		const auto a = lo - eye, b = hi - eye;
		for ( unsigned i = 0; i < count; ++i )
			if ( panels[i].contains( a, b ) )
				return false;
		return true;
	}
};
} // namespace orra
