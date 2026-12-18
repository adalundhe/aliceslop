#pragma once
#include "Game/Combat/ReceivingSkin.hpp"
#include "Game/City/Exposure.hpp"
#include "Game/Characters/Nell/FilmTracks.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

namespace orra::film {
using combat::ReceivingPose;
using combat::ReceivingSkin;

// A sparse address book into an immutable fitted surface. The upright rest
// projection selects candidates only. Locate always resolves an actual face,
// its depth, material and barycentric weights. No pose time is cached here.
struct Sheet {
	struct Site {
		V3 bind{};
		V3 bary{};
		uint32_t face = UINT32_MAX;
		explicit operator bool() const { return face != UINT32_MAX; }
	};

	static constexpr int Rate = 4;
	static constexpr int W = 2 * FilmColumns * Rate;
	static constexpr int H = 2 * FilmRows * Rate;
	std::array<uint32_t, W * H + 1> start{};
	std::vector<uint32_t> indices;
	const std::shared_ptr<const ReceivingSkin> surface;

	static V2 uv( V3 v ) { return chart( v ); }
	static float cross( V2 a, V2 b ) { return a.x * b.y - a.y * b.x; }

	explicit Sheet( std::shared_ptr<const ReceivingSkin> bound ) : surface( std::move( bound ) ) {
		if ( !surface || surface->faces.empty() )
			throw std::invalid_argument( "Empty fitted film receiver" );
		const auto& mesh = *surface;
		const auto fill = [&]( auto emit ) {
			for ( size_t id = 0; id < mesh.faces.size(); ++id ) {
				const auto& f = mesh.faces[id];
				if ( f.site != anatomy::Head )
					continue;
				const auto a = mesh.bind( f.v[0] ), b = mesh.bind( f.v[1] ), c = mesh.bind( f.v[2] );
				if ( std::max( { a.x, b.x, c.x } ) <= 0.f )
					continue;
				const V2 u = uv( a ) * Rate, v = uv( b ) * Rate, w = uv( c ) * Rate;
				const V2 lo = simd_min( u, simd_min( v, w ) ), hi = simd_max( u, simd_max( v, w ) );
				if ( !std::isfinite( lo.x + lo.y + hi.x + hi.y ) )
					throw std::invalid_argument( "Nonfinite film receiver" );
				if ( lo.x >= W || lo.y >= H || hi.x < 0 || hi.y < 0 )
					continue;
				const int y0 = int( std::max( 0.f, lo.y ) ), y1 = int( std::min( float( H - 1 ), hi.y ) );
				const int x0 = int( std::max( 0.f, lo.x ) ), x1 = int( std::min( float( W - 1 ), hi.x ) );
				for ( int y = y0; y <= y1; ++y )
					for ( int x = x0; x <= x1; ++x )
						emit( y * W + x, uint32_t( id ) );
			}
		};
		fill( [&]( int i, uint32_t ) { ++start[i + 1]; } );
		for ( int i = 0; i < W * H; ++i ) {
			if ( start[i + 1] > UINT32_MAX - start[i] )
				throw std::length_error( "Oversize receiver bins" );
			start[i + 1] += start[i];
		}
		if ( start.back() == 0 )
			throw std::invalid_argument( "No head in film rectangle" );
		indices.resize( start.back() );
		auto cursor = start;
		fill( [&]( int i, uint32_t id ) { indices[cursor[i]++] = id; } );
	}

	Site locate( V2 yz ) const {
		V2 q = uv( { 0, yz.x, yz.y } ) * Rate;
		if ( !( q.x >= 0 && q.y >= 0 && q.x < W && q.y < H ) )
			return {};
		const int i = int( q.y ) * W + int( q.x );
		const auto& mesh = *surface;
		Site hit{};
		for ( auto k = start[i]; k < start[i + 1]; ++k ) {
			const auto id = indices[k];
			const auto& f = mesh.faces[id];
			const auto a = mesh.bind( f.v[0] ), b = mesh.bind( f.v[1] ), c = mesh.bind( f.v[2] );
			V2 u = ( b - a ).yz, v = ( c - a ).yz, d = yz - a.yz;
			const float det = cross( u, v );
			if ( std::abs( det ) <= 1.e-9f )
				continue;
			const float s = cross( d, v ) / det, t = cross( u, d ) / det;
			if ( s < -.00001f || t < -.00001f || s + t > 1.00001f )
				continue;
			V3 w = simd_max( V3{}, V3{ 1.f - s - t, s, t } );
			w /= w.x + w.y + w.z;
			V3 p = a * w.x + b * w.y + c * w.z;
			if ( p.x <= hit.bind.x )
				continue;
			hit = { p, w, id };
		}
		if ( !hit )
			return {};
		// Do not step through the eye, mouth or a folded rim to reach skin.
		for ( uint32_t v : mesh.faces[hit.face].v )
			if ( mesh.material( v ) != 11 )
				return {};
		return hit;
	}

	// Transfer one local tangent displacement through the *deformed*
	// triangle, including expression, lids, neck and the active head pose.
	// Singular facets arrest the path instead of amplifying a displacement.
	struct Basis {
		V3 normal{}, s{}, t{}, u{}, v{};
		V3 rest( V3 delta ) const { return u * simd_dot( delta, s ) + v * simd_dot( delta, t ); }
		explicit operator bool() const { return simd_length_squared( normal ) > .5f; }
	};
	Basis basis( const Site& at, const ReceivingPose& pose ) const {
		if ( !at )
			return {};
		const auto& mesh = *surface;
		const auto& f = mesh.faces.at( at.face );
		V3 a = mesh.at( f.v[0], pose ), b = mesh.at( f.v[1], pose ) - a, c = mesh.at( f.v[2], pose ) - a;
		const V3 area = simd_cross( b, c );
		const float d = simd_length_squared( area );
		if ( !( d > 1.e-15f && d > 1.e-7f * simd_length_squared( b ) * simd_length_squared( c ) ) )
			return {};
		const V3 p = mesh.bind( f.v[0] );
		return { area / std::sqrt( d ), simd_cross( c, area ) / d, simd_cross( area, b ) / d,
				 mesh.bind( f.v[1] ) - p, mesh.bind( f.v[2] ) - p };
	}
};

// Optical redistribution within weather::Coating. The solver owns all
// deposited water and evaporation. Film runs neither generate droplets
// during shelter nor debit fabric, body, or world water a second time.
struct Runs {
	struct Line {
		Sheet::Site lead;
		std::array<V3, FilmSamples - 1> trail{};
		V3 velocity{};
		unsigned count = 0;
		float age = 0, life = 0, delay = 0, radius = 0, drag = 0, remaining = 0;
		bool moving() const { return bool( lead ) && remaining > 0.f; }
	};
	std::array<Line, FilmRuns> lines{};
	std::shared_ptr<const Sheet> contact;
	float pending = 0;
	uint32_t ordinal = 0;

	void attach( const std::shared_ptr<const ReceivingSkin>& mesh ) {
		if ( contact && mesh == contact->surface )
			return;
		auto next = std::make_shared<const Sheet>( mesh );
		*this = Runs{};
		contact = std::move( next );
	}
	bool active() const {
		for ( const auto& r : lines )
			if ( r.moving() )
				return true;
		return false;
	}
	bool needed( const weather::Coating& coat ) const {
		return contact && ( active() || pending > 0.f || coat.local.rain > 0.f || coat.local.spray > 0.f );
	}
	// An event counter picks sites on the exposed forehead and cheeks,
	// avoiding the orbital and oral margins. No wall or presentation time.
	static float sample( uint32_t n, uint32_t lane ) {
		uint32_t x = n * 0x9e3779b9u + lane * 0x85ebca6bu;
		x ^= x >> 16;
		x *= 0x7feb352du;
		x ^= x >> 15;
		x *= 0x846ca68bu;
		x ^= x >> 16;
		return float( x >> 8 ) * ( 1.f / 16777216.f );
	}

	bool start( const weather::Coating& coat ) {
		auto i = std::find_if( lines.begin(), lines.end(), []( const auto& l ) { return !l.moving(); } );
		if ( i == lines.end() )
			return false;
		for ( unsigned attempt = 0; attempt < 5; ++attempt ) {
			uint32_t k = ++ordinal;
			float side = sample( k, 0 ) > .5f ? 1.f : -1.f;
			bool brow = sample( k, 1 ) < .53f;
			float y = side * ( brow ? .28f + 4.62f * sample( k, 2 ) : 1.87f + 3.52f * sample( k, 2 ) );
			float z = brow ? 157.43f + 2.77f * sample( k, 3 ) : 151.97f + 2.04f * sample( k, 3 );
			const auto site = contact->locate( { y, z } );
			if ( !site || site.bind.x < 2.5f )
				continue;
			bool crowded = false;
			for ( const auto& l : lines )
				if ( l.moving() && simd_distance_squared( l.lead.bind, site.bind ) < .1369f )
					crowded = true;
			if ( crowded )
				continue;
			// Delay, damping and optical radius are material art controls,
			// not a skin friction measurement or an accounting of volume.
			Line line{};
			line.lead = site;
			line.delay = .025f + .19f * sample( k, 4 );
			line.life = .47f + 1.31f * sample( k, 5 );
			line.remaining = line.life;
			line.radius = ( .042f + .096f * sample( k, 6 ) ) * ( .63f + .37f * coat.drops );
			line.drag = 64.f + 112.f * sample( k, 7 );
			*i = line;
			return true;
		}
		return false;
	}

	void advance( Line& line, const ReceivingPose& pose, float wet, float dt ) {
		line.age += dt;
		line.remaining = std::max( 0.f, line.remaining - dt );
		if ( !line.moving() ) {
			line = {};
			return;
		}
		constexpr float fade = .18f;
		if ( line.remaining <= fade || line.age <= line.delay )
			return;
		const auto arrest = [&]() {
			line.remaining = std::min( line.remaining, fade );
			line.velocity = {};
		};
		const auto basis = contact->basis( line.lead, pose );
		if ( !basis ) {
			arrest();
			return;
		}
		const V3 n = basis.normal;
		const V3 gravity = { 0, 0, -980.665f };
		const auto tangent = [&]( V3 v ) { return v - simd_dot( n, v ) * n; };
		// Exact integration of constant drag over this committed substep.
		const float damping = line.drag * ( 1.65f - .65f * wet );
		const V3 goal = tangent( gravity ) / damping;
		const float retain = std::exp( -dt * damping );
		const V3 excess = tangent( line.velocity ) - goal;
		const V3 delta = goal * dt + excess * ( ( 1.f - retain ) / damping );
		line.velocity = goal + excess * retain;
		const V3 here = line.lead.bind;
		const V3 step = basis.rest( delta );
		if ( !std::isfinite( simd_length_squared( step ) ) || simd_length_squared( step ) > .09f ) {
			arrest();
			return;
		}
		const V3 search = here + step;
		auto next = contact->locate( search.yz );
		// An adjacent triangle may turn the edge. A projected depth gap
		// or the other side of a fold must never accept a free chord.
		if ( !next || simd_distance_squared( next.bind, search ) > .0025f ||
			 simd_distance_squared( next.bind, here ) > .09f ) {
			arrest();
			return;
		}
		if ( !line.count || simd_distance_squared( line.trail[0], next.bind ) > .017f ) {
			line.count = std::min( line.count + 1, unsigned( line.trail.size() ) );
			for ( unsigned j = line.count - 1; j > 0; --j )
				line.trail[j] = line.trail[j - 1];
			line.trail[0] = here;
		}
		line.lead = next;
	}

	void step( const weather::Coating& coat, const ReceivingPose& pose, float dt ) {
		if ( !( dt >= 0.f && dt <= 1.f / 60.f ) || !coat.local.valid() ||
			 !( coat.water >= 0 && coat.water <= 1.f ) || !( coat.drops >= 0 && coat.drops <= 1.f ) )
			throw std::invalid_argument( "Invalid fitted film step" );
		if ( !contact || dt == 0.f )
			return;
		for ( auto& line : lines )
			if ( line.moving() )
				advance( line, pose, coat.water, dt );
		const float supply = std::max( coat.local.rain, coat.local.spray );
		if ( supply <= 0.f || coat.water <= 0.f ) {
			pending = 0;
			if ( coat.water <= 0.f )
				lines = {};
			return;
		}
		pending += dt * supply * ( 6.f + 12.f * coat.water ) * coat.drops;
		if ( pending >= 1.f ) {
			pending -= 1.f;
			start( coat );
		}
	}

	// Pack only active paths. Mark the full support of each segment in
	// a coarse material-space mask so a pixel never scans every line.
	void draw( FilmTracks& packet ) const {
		packet = {};
		unsigned i = 0;
		for ( const auto& line : lines ) {
			if ( !line.moving() )
				continue;
			float strength = std::min( { 1.f, line.age / .09f, line.remaining / .18f } );
			strength = strength * strength * ( 3.f - 2.f * strength );
			float radius = line.radius * strength;
			if ( radius <= .001f )
				continue;
			auto& out = packet.lines[i];
			V3 prev = line.lead.bind;
			for ( unsigned j = 0; j <= line.count; ++j ) {
				const V3 q = j ? line.trail[j - 1] : line.lead.bind;
				float r = j ? radius * ( .51f - .44f * float( j ) / float( FilmSamples - 1 ) ) : radius;
				out.points[j] = simd_make_float4( q, r );
				mark( packet, i, q, prev, radius );
				prev = q;
			}
			++i;
		}
	}

	template <class Add> void visit( Add add ) const {
		if ( !ordinal && !pending && !active() )
			return;
		add( ordinal );
		add( pending );
		const auto point = [&]( V3 p ) {
			add( p.x );
			add( p.y );
			add( p.z );
		};
		for ( const auto& line : lines ) {
			add( line.lead.face );
			if ( !line.moving() )
				continue;
			point( line.lead.bind );
			point( line.lead.bary );
			point( line.velocity );
			add( line.age );
			add( line.life );
			add( line.delay );
			add( line.radius );
			add( line.drag );
			add( line.remaining );
			add( line.count );
			for ( unsigned j = 0; j < line.count; ++j )
				point( line.trail[j] );
		}
	}
};
} // namespace orra::film
