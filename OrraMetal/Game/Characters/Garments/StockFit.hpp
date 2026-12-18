#pragma once
#include "Game/Characters/Garments/Dress.hpp"
#include "Game/Physics/FacetContact.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <vector>

namespace orra {
// Stocking knit above the shared knee taper. These source corners are
// retained independently where an equal bind point has split normals.
// Runtime storage is bounded by the cut, never by the scene mesh.
struct StockFit {
	struct Corner {
		V3 rest;
		V2 swelling;
		float pelvis;
		DressPin pin;
	};
	struct Triangle {
		unsigned a, b, c;
	};
	struct Course {
		float z;
		std::vector<Triangle> faces;
	};
	struct Band {
		std::vector<Corner> corners;
		std::vector<Course> courses;
		unsigned faces = 0;
	};
	Band leg[2];
	size_t clothSites = 0;
	static constexpr unsigned capacity = 192, strips = 12;
	static void check( bool ok, const char* why ) {
		if ( !ok )
			throw std::runtime_error( why );
	}
	static float smooth( float lo, float hi, float x ) {
		const float u = std::clamp( ( x - lo ) / ( hi - lo ), 0.f, 1.f );
		return u * u * ( 3.f - 2.f * u );
	}
	StockFit( const Mesh& mesh, const DressStudy& dress ) : clothSites( dress.panel.guide.size() ) {
		for ( unsigned j = 0; j < mesh.indices.size(); j += 3 ) {
			const unsigned a = mesh.indices[j], b = mesh.indices[j + 1], c = mesh.indices[j + 2];
			const auto& v = mesh.vertices[a];
			if ( ( v.uv.w != 5.f && v.uv.w != 6.f ) || v.p.w != 2.f )
				continue;
			const float z =
				std::min( { float( v.p.z ), float( mesh.vertices[b].p.z ), float( mesh.vertices[c].p.z ) } );
			if ( z < 51.f )
				continue;
			const unsigned side = v.uv.w == 6.f;
			auto& cut = leg[side];
			auto add = [&]( unsigned site ) {
				const auto& q = mesh.vertices[site];
				check( q.uv.w == v.uv.w && q.p.w == 2.f, "Mixed leg knit triangle" );
				const auto pin =
					std::lower_bound( dress.pins.begin(), dress.pins.end(), site,
									  []( const auto& row, unsigned key ) { return row.site < key; } );
				check( pin != dress.pins.end() && pin->site == site, "Missing upper leg cloth pin" );
				const V3 p = q.p.xyz;
				const V2 swell = q.n.xy * ( .33f * smooth( 49, 62, p.z ) * ( 1.f - smooth( 71, 86, p.z ) ) );
				for ( unsigned k = 0; k < cut.corners.size(); ++k ) {
					const auto& s = cut.corners[k];
					if ( simd_distance_squared( s.rest, p ) == 0.f &&
						 simd_distance_squared( s.swelling, swell ) == 0.f && s.pin.ab == pin->ab &&
						 s.pin.cd == pin->cd && s.pin.st == pin->st )
						return k;
				}
				const unsigned index = unsigned( cut.corners.size() );
				check( index < capacity, "Upper leg contact mesh exceeds its chart capacity" );
				cut.corners.push_back( Corner{ p, swell, smooth( 69, 86, p.z ), *pin } );
				return index;
			};
			auto group = std::find_if( cut.courses.begin(), cut.courses.end(),
									   [&]( const auto& q ) { return q.z == z; } );
			if ( group == cut.courses.end() ) {
				check( cut.courses.size() < strips, "Upper leg cut has too many courses" );
				cut.courses.push_back( Course{ z, {} } );
				group = cut.courses.end() - 1;
			}
			// ORR2 winding is checked against the actual source normal.
			const auto cross = simd_cross( mesh.vertices[b].p.xyz - v.p.xyz, mesh.vertices[c].p.xyz - v.p.xyz );
			const bool reverse = simd_dot( cross, v.n.xyz ) < 0.f;
			group->faces.push_back( Triangle{ add( a ), add( reverse ? c : b ), add( reverse ? b : c ) } );
			++cut.faces;
		}
		for ( const auto& cut : leg ) {
			// Seven full courses of nineteen stitches, then seventeen
			// triangles on the upper return. Missing faces are fatal.
			check( cut.faces == 283 && cut.courses.size() == 8 && cut.corners.size() >= 152,
				   "Incomplete upper leg contact surface" );
		}
	}

	// A read-only sample of the current pose after dress integration.
	// The renderer tests these exact sites on both sides of a handoff.
	struct Surface {
		struct Range {
			V3 lo, hi;
		};
		struct Part {
			V3 cm[capacity];
			Range bounds[strips];
			Range outer;
		} part[2];
		const StockFit& cut;
		Surface( const StockFit& source, const auto& pose, std::span<const V4> cloth ) : cut( source ) {
			check( cloth.size() == cut.clothSites, "Missing posed knit field" );
			for ( unsigned side = 0; side < 2; ++side ) {
				const auto& leg = cut.leg[side];
				auto& live = part[side];
				for ( unsigned j = 0; j < leg.corners.size(); ++j ) {
					const auto& k = leg.corners[j];
					V3 q = k.rest;
					q.xy += k.swelling * pose.muscles[2][q.y > 0.f ? 1 : 0];
					const V4 local = simd_make_float4( q, 1.f );
					const V3 a = simd_mul( pose.bones[9 + 3 * side], local ).xyz;
					const V3 b = simd_mul( pose.bones[0], local ).xyz;
					live.cm[j] = a + k.pelvis * ( b - a ) + k.pin.read( cloth ).xyz;
				}
				live.outer = { live.cm[0], live.cm[0] };
				for ( unsigned j = 0; j < leg.courses.size(); ++j ) {
					const auto& group = leg.courses[j];
					const auto start = live.cm[group.faces.front().a];
					auto& box = live.bounds[j];
					box = { start, start };
					for ( auto f : group.faces ) {
						for ( auto index : { f.a, f.b, f.c } ) {
							box.lo = simd_min( box.lo, live.cm[index] );
							box.hi = simd_max( box.hi, live.cm[index] );
						}
					}
					live.outer.lo = simd_min( live.outer.lo, box.lo );
					live.outer.hi = simd_max( live.outer.hi, box.hi );
				}
			}
		}
		physics::FacetContact nearest( V3 p, float reach ) const {
			physics::FacetContact contact( reach );
			for ( unsigned side = 0; side < 2; ++side ) {
				const auto& live = part[side];
				if ( !contact.near( p, live.outer.lo, live.outer.hi ) )
					continue;
				const auto& band = cut.leg[side];
				for ( unsigned k = 0; k < band.courses.size(); ++k ) {
					const auto& box = live.bounds[k];
					if ( !contact.near( p, box.lo, box.hi ) )
						continue;
					for ( auto f : band.courses[k].faces )
						contact.consider( p, live.cm[f.a], live.cm[f.b], live.cm[f.c] );
				}
			}
			return contact;
		}
	};
};
} // namespace orra
