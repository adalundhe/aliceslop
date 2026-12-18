#pragma once
#include "Game/Characters/Garments/Weave.hpp"
#include <array>
#include <span>
#include <stdexcept>
#include <vector>

namespace orra::weave {
// Dry working estimates at a 5 cm gauge length. Directional stiffness
// is N/m. Mass is kg per square metre, damping is reciprocal seconds.
// The shape carrier (muscle, stitched cut, dress or inlaid trim) owns
// its low frequencies. Relative strain lives in the panel graph.
struct Fabric {
	float kgM2, warp, fill, bias, folded, bend, damping, drag, friction;
};
enum Material : uint8_t {
	Broadcloth,
	Taffeta,
	Lawn,
	Scallop,
	Velvet,
	Twill,
	SilkTape,
	Knit,
	Canvas,
	Gauze,
	Hide,
	Count
};
inline constexpr std::array<Fabric, Count> goods{ { { .327f, 260, 190, 63, 24, 12, 11.2f, 1.10f, .11f },
													{ .108f, 174, 133, 22, 8.4f, 3.7f, 7.5f, 1.24f, .047f },
													{ .088f, 119, 106, 26, 7.5f, 4.2f, 9.2f, .84f, .10f },
													{ .067f, 78, 46, 10, 4.5f, 1.8f, 8.9f, .49f, .14f },
													{ .368f, 235, 171, 38, 16, 8.6f, 14.f, 1.19f, .143f },
													{ .214f, 361, 242, 71, 27, 17, 12.4f, 1.07f, .092f },
													{ .154f, 296, 49, 13, 6.9f, 2.6f, 6.35f, 1.21f, .059f },
													{ .205f, 71, 28, 9, 3.1f, 1.55f, 12.f, .87f, .092f },
													{ .424f, 476, 411, 110, 39, 24, 15.5f, 1.08f, .13f },
													{ .059f, 63, 37, 8, 3.2f, 1.3f, 6.4f, .32f, .11f },
													{ .695f, 655, 495, 151, 92, 40, 18.f, 1.07f, .083f } } };
// At full capillary saturation. Local costume estimates for water
// mass relative to dry mass, softening, damping and pressure drag.
// Indexed by the same material as stretch, bend and seam take-up.
struct Uptake {
	float load, soften, damping, drag;
};
inline constexpr std::array<Uptake, Count> uptake{ { { 1.12f, .19f, .68f, .08f },
													 { .38f, .12f, .44f, .11f },
													 { 1.31f, .31f, .79f, .19f },
													 { .83f, .25f, .43f, .21f },
													 { 1.53f, .22f, .95f, .06f },
													 { .92f, .16f, .51f, .11f },
													 { .49f, .14f, .48f, .10f },
													 { 1.21f, .32f, .93f, .26f },
													 { .97f, .15f, .55f, .08f },
													 { .69f, .21f, .56f, .41f },
													 { .21f, .11f, .29f, .017f } } };
// A short group of stitches at an attachment. Stiffness describes a
// bundle over the working length, including take-up of the fabric.
// Thread mass and width are per strand. Reserve is fractional slack.
struct Thread {
	float metresPerStitch, tensile, reserve, allowanceM, kgM, diameterM;
	constexpr float ends( float length ) const { return std::max( 1.f, length / metresPerStitch ); }
};
enum Join : uint8_t { Baste, Fell, Bind, Lace, Tack, Joins };
inline constexpr std::array<Thread, Joins> sewing{ { { .0084f, 53, .054f, .004f, .000046f, .00034f },
													 { .0029f, 214, .011f, .014f, .000112f, .00044f },
													 { .0037f, 147, .018f, .009f, .000068f, .00038f },
													 { .0051f, 69, .039f, .005f, .000041f, .00031f },
													 { .0020f, 287, .004f, .012f, .00015f, .00056f } } };
struct Guide {
	V3 restCm{}, normal{};
	float areaM2 = 0;
	float freeM = 0;  // beyond this the backing, lining or body is met
	float follow = 0; // attachment frequency in radians/s
	float drive = 0;  // share of the attachment's specific acceleration
	float inverseKg = 0;
	Material fabric{};
	uint8_t part = 0;
	float seamKg = 0;
	// A panel can be pressed farther than its free motion
	// around the carrier permits. A zero value has no reserve.
	float pressCm = 0.f;
	float excursionCm() const { return freeM > 0.f ? std::max( 100.f * freeM, pressCm ) : 0.f; }
};
enum class Axis : uint8_t { Warp, Fill, Bias, Bend, Stitch };
struct Edge {
	unsigned a, b;
	float restM, k, kFold, slack, allowance;
	Axis axis;
};
struct Panel {
	std::vector<Guide> guide;
	std::vector<Edge> edge;
	void link( unsigned a, unsigned b, Axis mode, Join join = Baste, float span = .045f ) {
		if ( a == b || a >= guide.size() || b >= guide.size() || join >= Joins )
			throw std::invalid_argument( "Invalid panel or seam endpoints" );
		const float len = simd_distance( guide[a].restCm, guide[b].restCm ) * .01f;
		const auto& f = goods.at( guide[a].fabric );
		if ( !std::isfinite( len ) || !std::isfinite( span ) || span <= 0 )
			throw std::invalid_argument( "Invalid seam dimensions" );
		if ( mode == Axis::Stitch ) {
			auto& yarn = sewing[join];
			float count = yarn.ends( span );
			float threadMass =
				.5f * yarn.kgM * count * ( yarn.metresPerStitch + 2.f * ( yarn.allowanceM + len ) );
			guide[a].seamKg += threadMass;
			guide[b].seamKg += threadMass;
			// Span plus the return through the seam allowance takes
			// tension. A thread can slack off but never acts as a strut.
			edge.push_back( { a, b, len, count * yarn.tensile, 0.f,
							  yarn.reserve * ( len + 2.f * yarn.allowanceM ), yarn.allowanceM, mode } );
			return;
		}
		if ( len < .00001f )
			return;
		float rate = mode == Axis::Warp	  ? f.warp
					 : mode == Axis::Fill ? f.fill
					 : mode == Axis::Bias ? f.bias
										  : f.bend;
		const float gauge = std::clamp( .05f / len, .24f, 2.85f );
		edge.push_back(
			{ a, b, len, rate * gauge, ( mode == Axis::Bend ? rate : f.folded ) * gauge, 0, 0, mode } );
	}
	void finish() {
		if ( guide.empty() || edge.empty() )
			throw std::invalid_argument( "No active cloth constraints" );
		for ( auto& s : guide ) {
			if ( !( s.areaM2 > 0 && s.areaM2 < 1.f && s.freeM >= 0 && s.pressCm >= 0 &&
					std::isfinite( s.pressCm ) && s.follow > 0 && s.drive >= 0 &&
					simd_length_squared( s.normal ) > .92f && simd_length_squared( s.normal ) < 1.08f ) )
				throw std::invalid_argument( "Malformed textile patch" );
			auto mass = goods.at( s.fabric ).kgM2 * s.areaM2 + s.seamKg;
			s.inverseKg = s.freeM > 0 ? 1.f / mass : 0.f;
		}
	}
};
struct Support {
	V3 cm, normal; // world axes relative to the local origin
};
struct Mark {
	V3 displacement{}, speed{}, baseSpeed{};
	V3 priorCm{}, point{};
	float strain = 0, buckle = 0, tensionN = 0, shortening = 0;
	float inverseKg = 0, softening = 0;
	bool loaded = false; // A committed external constraint, cleared on release or reset.
};
struct Pull {
	float lambda = 0, target = 0;
};
inline V3 limited( V3 v, float length ) {
	float sq = simd_length_squared( v );
	if ( sq > length * length )
		return v * ( length / std::sqrt( sq ) );
	return v;
}
// Step the relative part of a surface in world axes. Close-fitting
// panels stay on their carrier. Flexible spans exchange load via edges.
// A camera cut is deliberately absent from the integration inputs.
// One read-only coefficient per registered link of this instance.
// Empty means all links are intact. The rest metric, vertex order and
// authored stiffnesses on the shared panel are never overwritten.
struct Bond {
	float tensile = 1;
	bool open() const { return tensile == 0; }
};
struct Loom {
	// The carrier follows the dressed pose. It is not a rigid collision
	// plane if a supported load has just pushed that patch farther in.
	// Give the existing damped spring its original initial displacement.
	// No impulse, extra animation clock, or new indentation is added.
	static V3 seat( const Guide& g, const Mark& m, V3 normal, V3 d ) {
		float travel = g.freeM;
		float inside = .19f * travel;
		if ( m.loaded && g.freeM > 0.f && g.pressCm > 0.f ) {
			const auto prior = limited( m.displacement, .01f * g.excursionCm() );
			travel = std::max( travel, simd_length( prior ) );
			inside = std::max( inside, -simd_dot( prior, normal ) );
		}
		d -= normal * std::min( 0.f, simd_dot( d, normal ) + inside );
		return limited( d, travel );
	}
	static bool pressed( const Guide& g, const Mark& m, V3 normal, bool moved ) {
		if ( !( m.loaded || moved ) || !( g.freeM > 0.f && g.pressCm > 0.f ) )
			return false;
		return simd_length_squared( m.displacement ) > g.freeM * g.freeM ||
			   simd_dot( m.displacement, normal ) < -.19f * g.freeM;
	}

	std::vector<Mark> mark;
	std::vector<Pull> pull;
	V3 origin{};
	bool initialized = false;
	void prepare( const Panel& panel ) {
		mark.assign( panel.guide.size(), {} );
		pull.assign( panel.edge.size(), {} );
		initialized = false;
	}
	void targets( const Panel& panel, std::span<const Support> frame, std::span<const Bond> links = {} ) {
		if ( !links.empty() && links.size() != panel.edge.size() )
			throw std::invalid_argument( "Condition outside the registered panel" );
		// Rest metric follows the coarse cut on very large bends. Strain
		// inside its elastic window is resisted in full. Keep one
		// multiplier per constraint for all passes through this substep.
		for ( size_t i = 0; i < panel.edge.size(); ++i ) {
			const auto& e = panel.edge[i];
			if ( !links.empty() && links[i].open() ) {
				pull[i] = {};
				continue;
			}
			const bool seam = e.axis == Axis::Stitch;
			const float len = .01f * simd_distance( frame[e.b].cm, frame[e.a].cm );
			const float maximum = .14f * e.restM;
			float stretch = std::clamp( len - e.restM, -maximum, maximum );
			// Do not reset thread length to the stretched garment. The
			// distance includes a fixed allowance for entry and return.
			pull[i] = { 0, seam ? e.restM + e.slack : len - stretch };
			if ( !seam && e.axis != Axis::Bend ) {
				float fraction = stretch / e.restM;
				for ( auto j : { e.a, e.b } ) {
					auto& m = mark[j];
					m.buckle = std::max( m.buckle, -fraction );
				}
			}
		}
	}
	void solve( const Panel& panel, std::span<const Support> frame, V3 rootCm, V3 airMps, float dt, bool reset,
				V4 saturation = {}, std::span<const Bond> links = {} ) {
		if ( !links.empty() &&
			 ( links.size() != panel.edge.size() || std::any_of( links.begin(), links.end(), []( Bond q ) {
				   return !( q.tensile >= 0 && q.tensile <= 1 );
			   } ) ) )
			throw std::invalid_argument( "Invalid textile bond" );
		if ( frame.size() != mark.size() || panel.guide.size() != mark.size() ||
			 pull.size() != panel.edge.size() ||
			 !std::isfinite( simd_length_squared( rootCm ) + simd_length_squared( airMps ) ) ||
			 !( dt > 0 && dt <= .025f ) || !simd_all( saturation >= 0.f ) || !simd_all( saturation <= 1.f ) )
			throw std::invalid_argument( "Cloth input, station or step mismatch" );
		if ( !initialized || reset ) {
			for ( size_t i = 0; i < mark.size(); ++i ) {
				mark[i] = {};
				mark[i].priorCm = frame[i].cm;
				mark[i].point = frame[i].cm * .01f;
			}
			targets( panel, frame, links );
			origin = rootCm;
			initialized = true;
			return;
		}
		const V3 stepCm = rootCm - origin;
		origin = rootCm;
		for ( size_t i = 0; i < mark.size(); ++i ) {
			auto& m = mark[i];
			const auto& s = panel.guide[i];
			const auto& f = goods[s.fabric];
			const auto& water = uptake[s.fabric];
			// Rest heights stay with their garment as it lifts off the leg.
			const float band = std::clamp( ( 94.f - s.restCm.z ) * .032f + .70f, 0.f, 3.f );
			const int zone = std::min( 2, int( band ) );
			float wet = saturation[zone] + ( saturation[zone + 1] - saturation[zone] ) * ( band - zone );
			m.inverseKg = s.inverseKg / ( 1.f + wet * water.load );
			m.softening = wet * water.soften;
			V3 transported = ( frame[i].cm - m.priorCm + stepCm ) * ( .01f / dt );
			V3 change = transported - m.baseSpeed;
			m.baseSpeed = transported;
			m.priorCm = frame[i].cm;
			m.point = frame[i].cm * .01f;
			m.tensionN = m.buckle = m.strain = m.shortening = 0;
			if ( s.inverseKg == 0 )
				continue;
			V3 relative = airMps - transported - m.speed;
			V3 drag = panelDrag( relative, frame[i].normal, s.areaM2, f.drag * ( 1.f + wet * water.drag ),
								 f.friction );
			auto inertial = limited( -change * s.drive, s.freeM * ( .21f / dt ) );
			// Implicit spring toward the garment's own hanging equilibrium.
			float damping = 1.f + dt * f.damping * ( 1.f + wet * water.damping );
			float k = dt * s.follow * s.follow;
			V3 velocity =
				( m.speed + inertial + limited( drag * ( dt * m.inverseKg ), simd_length( relative ) * .74f ) -
				  k * m.displacement ) /
				( damping + dt * k );
			m.point += m.displacement + dt * velocity;
		}
		targets( panel, frame, links );
		for ( size_t i = 0; i < mark.size(); ++i ) {
			auto& m = mark[i];
			// Shortening a fold drives cloth outward, away from its backing.
			m.point += frame[i].normal * ( panel.guide[i].freeM * m.buckle * .058f );
		}
		for ( int pass = 0; pass < 4; ++pass ) {
			for ( size_t n = 0; n < panel.edge.size(); ++n ) {
				const auto i = ( pass & 1 ) ? panel.edge.size() - 1 - n : n;
				const auto& e = panel.edge[i];
				if ( !links.empty() && links[i].open() )
					continue;
				auto& p = pull[i];
				auto& a = mark[e.a];
				auto& b = mark[e.b];
				float wa = a.inverseKg, wb = b.inverseKg;
				if ( wa + wb == 0 )
					continue;
				V3 dir = b.point - a.point;
				float len = simd_length( dir );
				if ( len < 1.e-7f )
					continue;
				float gap = len - p.target;
				bool cord = e.axis == Axis::Stitch;
				float k = cord || gap >= 0 ? e.k : e.kFold;
				if ( !links.empty() && ( cord || gap >= 0 ) )
					k *= links[i].tensile;
				// A thread carries tensile load. Wet bias and bend lose
				// stiffness faster than the bound edge.
				k *= 1.f - ( cord ? .16f : e.axis == Axis::Bend ? .67f : .5f ) * ( a.softening + b.softening );
				// A bias panel becomes much harder to extend near lock.
				float strain = gap / std::max( .001f, e.restM );
				if ( !cord && strain > .035f )
					k *= 1.f + std::min( 4.f, 26.f * ( strain - .035f ) );
				float dl = project( gap, wa + wb, k, dt, p.lambda, cord );
				V3 delta = dir * ( dl / len );
				a.point -= delta * wa;
				b.point += delta * wb;
				if ( pass == 3 && cord ) {
					float load = tension( p.lambda, dt );
					a.tensionN += load;
					b.tensionN += load;
				}
			}
			for ( size_t i = 0; i < mark.size(); ++i ) {
				auto& m = mark[i];
				const auto& s = panel.guide[i];
				V3 originM = frame[i].cm * .01f;
				V3 d = m.point - originM;
				m.point = originM + seat( s, m, frame[i].normal, d );
			}
		}
		for ( size_t i = 0; i < mark.size(); ++i ) {
			auto& m = mark[i];
			auto target = m.point - frame[i].cm * .01f;
			m.speed = limited( ( target - m.displacement ) / dt, 3.3f );
			m.displacement = target;
		}
	}
	// Read the resolved geometry once all contact corrections are in.
	// Keep shortening separate from extension. Selecting the larger
	// signed edge flips the response at a tie across warp and fill.
	void measureStrain( const Panel& panel, const auto& pointM, std::span<const Bond> links = {} ) {
		if ( !links.empty() && links.size() != panel.edge.size() )
			throw std::invalid_argument( "Unregistered strain links" );
		if ( !initialized || mark.size() != panel.guide.size() || pull.size() != panel.edge.size() )
			throw std::logic_error( "Missing cloth solution for strain" );
		for ( auto& m : mark )
			m.strain = m.shortening = 0.f;
		for ( size_t i = 0; i < panel.edge.size(); ++i ) {
			const auto& e = panel.edge[i];
			if ( ( !links.empty() && links[i].open() ) || e.axis == Axis::Bend || e.axis == Axis::Stitch ||
				 panel.guide[e.a].inverseKg + panel.guide[e.b].inverseKg == 0.f )
				continue;
			const float gap = simd_distance( pointM( e.a ), pointM( e.b ) ) - pull[i].target;
			const float ratio = gap / std::max( .001f, e.restM );
			for ( auto id : { e.a, e.b } ) {
				auto& m = mark[id];
				m.strain = std::max( m.strain, ratio );
				m.shortening = std::max( m.shortening, -ratio );
			}
		}
		for ( auto& m : mark )
			m.strain -= m.shortening;
	}
};
} // namespace orra::weave
