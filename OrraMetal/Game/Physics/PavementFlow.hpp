#pragma once
#include "Game/Physics/PavementSection.hpp"
#include "Game/Physics/SurfaceLiquid.hpp"
#include <bit>

namespace orra::physics::pavement {
// Solve on one shared piece of wetted edge. A flux on A is always
// the very same flux on B. Pressure is gauge relative to the other
// side. Its sources can include a contact load and capillary curvature.
struct Skin {
	float rho{ 1000.f }, sigma{ .07274f }, nu{}, n2{}, asperityM{}, cosSpan{}, gaugePa{}, pressurePa{};
};
struct Site {
	Skin skin{};
	float depthM{}, headM{}, covered{}, sky{ 1 };
	V2 aperture{}; // liquid cross-section per metre used by the last solve
	V2 pending{};
	float radialJm2{};
	V2 flow{}; // east and north positive, m²/s across the entire face
};
inline float slopeCurvature( float highMinusCentre, float spanM ) {
	const float t = highMinusCentre / spanM;
	return t / ( spanM * std::sqrt( 1 + t * t ) );
}
struct Face {
	Profile bed{};
	Gate east{}, north{};
};
struct Shape {
	Profile::Store storage;
	Gate::Store rim;
	std::vector<Face> patches;
	std::vector<double> heights;
	// Inter-page faces are traced against both sides like interior
	// edges. A null neighbour means the edge is a solid wall.
	void survey( const Grid& g, const Grid* east = nullptr, const Grid* north = nullptr ) {
		const int n = g.n;
		if ( ( east && east->n != n ) || ( north && north->n != n ) )
			throw std::invalid_argument( "Mismatched pavement partitions" );
		patches.resize( g.part.size() );
		storage.knots.clear();
		rim.lines.clear();
		for ( int y = 0; y < n; y++ )
			for ( int x = 0; x < n; x++ ) {
				int i = x + n * y;
				const auto& p = g.part[i];
				auto& f = patches[i];
				f = { p.bed.compile( storage, g.pitch * g.pitch, heights ), {}, {} };
				if ( x + 1 < n || east ) {
					const auto& e = x + 1 < n ? g.part[i + 1] : east->part[y * n];
					f.east = Gate::stitch( rim, p.edge[Patch::East], e.edge[Patch::West], g.pitch );
				}
				if ( y + 1 < n || north ) {
					const auto& e = y + 1 < n ? g.part[i + n] : north->part[x];
					f.north = Gate::stitch( rim, p.edge[Patch::North], e.edge[Patch::South], g.pitch );
				}
			}
	}
};
// g in m/s², nu in m²/s, bed-friction coefficient n in s/m^(1/3).
// A head below both sides of an edge cannot drive a flux. Across a
// partially flooded slot integrate h^3, not the cube of the mean h.
struct Forcing {
	float seconds, gravity, nu, gravityN2;
	V2 lateral{}, stressM2s2{};
};
// One implicit update on a dual face. Record the part of the
// kinetic budget actually transferred to the solid in the new
// velocity. Reversible pressure, pinned reaction and a numerical
// limit on donor volume cannot be spent as abrasion work.
struct Traction {
	V2 impulseNsM2{};
	V2 workJm2{};
	void record( int axis, float attempted, float damped, float accepted, float depth, float rho ) {
		if ( !( accepted * damped > 0 && depth > 0 ) )
			return;
		// When an upstream constraint binds, reduce the paid reaction
		// along with the amount of liquid which entered this transfer.
		const float applied = ( attempted - damped ) * rho * ( accepted / damped );
		impulseNsM2[axis] = applied;
		workJm2[axis] = std::max( 0.f, applied * ( accepted / depth ) );
	}
};
struct SupportLoad {
	V2 impulseNsM2{};
	double workJm2{};
};
inline float transfer( const Gate::Store& rim, Gate gate, const Site& a, const Site& b, float lengthM,
					   const Forcing& r, int axis, float sky, float impulse = 0, V2* sectionM = nullptr,
					   Traction* forcePaid = nullptr ) {
	if ( sectionM )
		( *sectionM )[axis] = 0;
	if ( !gate.size || !( a.depthM > 0 || b.depthM > 0 ) )
		return 0;
	const float h = std::max( a.headM, b.headM );
	if ( !( h > gate.bottomM ) )
		return 0;
	const auto section = gate.at( rim, h );
	if ( !( section.meanM > 0 ) )
		return 0;
	const float d = float( std::sqrt( section.cubeM3 / section.meanM ) );
	const float rho = .5f * ( a.skin.rho + b.skin.rho );
	const float nu = a.skin.nu > 0 && b.skin.nu > 0 ? .5f * ( a.skin.nu + b.skin.nu ) : r.nu;
	const float drag =
		a.skin.n2 > 0 && b.skin.n2 > 0 ? r.gravity * .5f * ( a.skin.n2 + b.skin.n2 ) : r.gravityN2;
	const float inv = 1.f / ( lengthM * rho );
	// Momentum from the two actual hydrostatic pressure integrals.
	// A deep void behind a dry sill is not additional upstream head.
	const float lower = std::min( a.headM, b.headM );
	const auto other = lower < h ? gate.at( rim, lower ) : section;
	const float gravityTerm =
		std::copysign( float( ( section.squareM2 - other.squareM2 ) * .5 ), a.headM - b.headM ) * r.gravity /
		lengthM;
	const float acceleration = r.lateral[axis] + ( a.skin.pressurePa - b.skin.pressurePa ) * inv;
	// Surface-tension gradients need a shared surface, even in a notch.
	const float tension = float( other.fraction ) * ( b.skin.sigma - a.skin.sigma ) * inv;
	const float force = gravityTerm + acceleration * float( section.meanM ) +
						float( section.fraction ) * sky * r.stressM2s2[axis] + tension;
	if ( sectionM )
		( *sectionM )[axis] = float( section.meanM );
	// Loss of aperture removes its share of momentum. A draining film
	// cannot keep the old discharge when a thin rivulet is all that remains.
	const float in =
		a.aperture[axis] > 0 ? a.flow[axis] * std::min( 1.f, float( section.meanM ) / a.aperture[axis] ) : 0.f;
	// A local impulse is a momentum per plan area divided by density.
	// Half goes to each staggered neighbour, as far as the wetted
	// cross-section allows. A closed edge takes the unused reaction.
	auto admitted = [&]( const Site& p ) {
		return p.depthM > 0 ? p.pending[axis] * std::min( 1.f, float( section.meanM ) / p.depthM ) : 0.f;
	};
	impulse += .5f * ( admitted( a ) + admitted( b ) );
	float attempt = in + impulse + r.seconds * force;
	// Opposing outward impulses meet at the same wetted edge. Only
	// the kinetic budget which the two sites assigned to this edge
	// can become motion. Existing cross-flow may instead take energy
	// out of the pulse. Closed or unserved sectors return no impulse.
	const float outward = .25f * ( a.radialJm2 - b.radialJm2 );
	if ( outward != 0 ) {
		const float j = 2.f * std::abs( outward ) * float( section.meanM ) / rho;
		const auto scale = std::sqrt( attempt * attempt + j ) + std::abs( attempt );
		if ( scale > 0 )
			attempt += std::copysign( j / scale, outward );
	}
	// Bound the opposing force at moving contact lines. The wetted
	// difference vanishes on already flooded faces. Exposed asperity
	// height controls the additional projected length of a pinned line.
	const float contrast = std::abs( a.covered - b.covered );
	const float limitA = a.skin.sigma * a.skin.cosSpan, limitB = b.skin.sigma * b.skin.cosSpan;
	const float rough = .5f * ( a.skin.asperityM + b.skin.asperityM );
	const float pin = r.seconds * .5f * ( limitA + limitB ) * contrast * float( section.fraction ) * inv *
					  ( 1 + rough / ( rough + d ) );
	attempt -= std::clamp( attempt, -pin, pin );
	const float mobility = wetting::viscousMobility( d, rough );
	if ( !( mobility > 0 ) )
		return 0;
	const float q = wetting::resisted( attempt, float( section.meanM ), d, drag, r.seconds, nu / mobility );
	// The energy of the pressure field is bounded by the upstream water
	// column. Even wind cannot pump a dry donor across a raised face.
	if ( !q )
		return 0;
	const auto& from = q > 0 ? a : b;
	if ( !( from.headM > gate.bottomM && from.depthM > 0 ) )
		return 0;
	const float limit = .2499999f * lengthM / r.seconds;
	const float accepted = std::copysign( std::min( std::abs( q ), from.depthM * limit ), q );
	if ( forcePaid )
		forcePaid->record( axis, attempt, q, accepted, float( section.meanM ), rho );
	return accepted;
}
struct Block {
	int n = 0;
	std::vector<Site> film;
	std::vector<V2> next, passage;
	std::vector<Traction> reaction;
	Shape mesh;
	void survey( const Grid& g, const Grid* east = nullptr, const Grid* north = nullptr ) {
		n = g.n;
		film.assign( n * n, {} );
		next.assign( n * n, {} );
		passage.assign( n * n, {} );
		reaction.assign( n * n, {} );
		mesh.survey( g, east, north );
		for ( int i = 0; i < n * n; i++ )
			place( i, 0. );
	}
	float pitchM() const { return .5f / n; }
	void place( int k, double h ) {
		auto& c = film[k];
		c.depthM = std::max( 0.f, float( h ) );
		const auto v = mesh.patches[k].bed.surface( mesh.storage, c.depthM );
		c.headM = float( v.levelM );
		c.covered = float( v.coverage );
	}
	double sum() const {
		double q = 0;
		for ( const auto& a : film )
			q += a.depthM;
		return q / film.size();
	}
	// Curvature uses only the continuous fraction of a common face.
	// The owner of each face is its lower-addressed site. A bend, wall
	// or dry crest separates nearby pools even when both sides are wet.
	void pressure( const Block* west = nullptr, const Block* east = nullptr, const Block* south = nullptr,
				   const Block* north = nullptr ) {
		const float pitch = pitchM();
		for ( int y = 0; y < n; y++ )
			for ( int x = 0; x < n; x++ ) {
				const int k = x + n * y;
				auto& a = film[k];
				if ( !( a.depthM > 0 ) ) {
					a.skin.pressurePa = 0;
					continue;
				}
				float curvature = 0;
				auto reach = [&]( const Block* b, int id, const Block* owner, Gate g ) {
					const auto& other = b->film[id];
					if ( other.depthM > 0 && other.headM != a.headM ) {
						const float w =
							float( g.at( owner->mesh.rim, std::min( a.headM, other.headM ) ).fraction );
						curvature += w * slopeCurvature( other.headM - a.headM, pitch );
					}
				};
				const auto& face = mesh.patches[k];
				if ( x )
					reach( this, k - 1, this, mesh.patches[k - 1].east );
				else if ( west )
					reach( west, k + n - 1, west, west->mesh.patches[k + n - 1].east );
				if ( x + 1 < n )
					reach( this, k + 1, this, face.east );
				else if ( east )
					reach( east, n * y, this, face.east );
				if ( y )
					reach( this, k - n, this, mesh.patches[k - n].north );
				else if ( south )
					reach( south, x + n * ( n - 1 ), south, south->mesh.patches[x + n * ( n - 1 )].north );
				if ( y + 1 < n )
					reach( this, k + n, this, face.north );
				else if ( north )
					reach( north, x, this, face.north );
				a.skin.pressurePa = a.skin.gaugePa - a.skin.sigma * curvature;
			}
	}
	V2 propose( const Forcing& r, const Block* east = nullptr, const Block* north = nullptr ) {
		V2 exported{};
		for ( int y = 0; y < n; y++ )
			for ( int x = 0; x < n; x++ ) {
				const int k = x + n * y;
				const auto& a = film[k];
				const auto& f = mesh.patches[k];
				V2 q{};
				passage[k] = {};
				reaction[k] = {};
				if ( x + 1 < n || east ) {
					const auto& b = x + 1 < n ? film[k + 1] : east->film[n * y];
					q.x = transfer( mesh.rim, f.east, a, b, pitchM(), r, 0, .5f * ( a.sky + b.sky ), 0,
									&passage[k], &reaction[k] );
				}
				if ( y + 1 < n || north ) {
					const auto& b = y + 1 < n ? film[k + n] : north->film[x];
					q.y = transfer( mesh.rim, f.north, a, b, pitchM(), r, 1, .5f * ( a.sky + b.sky ), 0,
									&passage[k], &reaction[k] );
				}
				if ( x + 1 == n )
					exported.x += q.x;
				if ( y + 1 == n )
					exported.y += q.y;
				next[k] = q;
			}
		return exported / float( n );
	}
	// Each dual strip spans half of both neighbouring control
	// volumes. Resolve a face once, then assemble the two halves in
	// the receiving site's own pass. Signed reactions may cancel.
	SupportLoad support( int x, int y, const Block* west, const Block* south ) const {
		const int k = x + n * y;
		const auto& a = reaction[k];
		const auto* l = x ? &reaction[k - 1] : west ? &west->reaction[k + n - 1] : nullptr;
		const auto* b = y ? &reaction[k - n] : south ? &south->reaction[x + n * ( n - 1 )] : nullptr;
		return { .5f * ( a.impulseNsM2 + V2{ l ? l->impulseNsM2.x : 0.f, b ? b->impulseNsM2.y : 0.f } ),
				 .5 * ( double( a.workJm2.x ) + a.workJm2.y + ( l ? l->workJm2.x : 0. ) +
						( b ? b->workJm2.y : 0. ) ) };
	}
	V2 incoming( int x, int y, const Block* west, const Block* south ) const {
		int i = x + n * y;
		return V2{ x	  ? next[i - 1].x
				   : west ? west->next[i + n - 1].x
						  : 0.f,
				   y	   ? next[i - n].y
				   : south ? south->next[x + n * ( n - 1 )].y
						   : 0.f };
	}
	// Reconstruct velocity from the two fluxes and the sections on
	// which they were solved. The receiver may have soaked up nearly
	// everything by the time the new frame is sampled.
	V2 centreVelocity( int x, int y, const Block* west, const Block* south ) const {
		int k = x + n * y;
		const auto q = next[k] + incoming( x, y, west, south );
		const auto a = passage[k] + V2{ x	   ? passage[k - 1].x
										: west ? west->passage[k + n - 1].x
											   : 0.f,
										y		? passage[k - n].y
										: south ? south->passage[x + n * ( n - 1 )].y
												: 0.f };
		return V2{ a.x > 0 ? q.x / a.x : 0.f, a.y > 0 ? q.y / a.y : 0.f };
	}
	void advance( float dt, const Block* west = nullptr, const Block* south = nullptr ) {
		const double scale = dt / double( pitchM() );
		for ( int y = 0; y < n; y++ )
			for ( int x = 0; x < n; x++ ) {
				int k = x + n * y;
				const auto v = next[k], u = incoming( x, y, west, south );
				auto& a = film[k];
				double h = a.depthM + scale * ( ( double( u.x ) + u.y ) - ( double( v.x ) + v.y ) );
				if ( h < -1.e-10 )
					throw std::domain_error( "Negative paving depth" );
				a.flow = v;
				a.aperture = passage[k];
				a.pending = {};
				a.radialJm2 = 0.f;
				place( k, h );
			}
	}
};
} // namespace orra::physics::pavement
