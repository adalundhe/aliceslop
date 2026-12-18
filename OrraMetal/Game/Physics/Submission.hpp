#pragma once
#include "Game/Physics/ParticleFrame.h"
#include "Game/Physics/SurfaceDraw.h"
#include "Game/Physics/Particles.hpp"
#include "Game/Physics/Marker.hpp"
#include <algorithm>
#include <memory>
#include <bit>

namespace orra::physics {
// This cache belongs to the observing renderer. It cannot change a
// simulation digest. Current/old keys never alias a recycled pool slot.
struct Counts {
	unsigned opaque{}, transparent{};
};
class Submission {
public:
	static constexpr unsigned capacity = Particles::maximum + maxBodies + 256;
	static bool fieldSample( const Particle& q ) {
		return q.precipitation && ( q.material == Material::Water || q.material == Material::Sleet ||
									q.material == Material::Snow );
	}
	Counts write( std::span<ParticleInstance> out, V3 offset, bool cut, std::span<const Collider> fixtures,
				  std::span<const Body> bodies, std::span<const Particle> particles, V3 simulationOrigin = {},
				  const SurfaceLinks& links = {}, bool weatherField = false ) {
		const auto skip = [&]( const Particle& item ) { return weatherField && fieldSample( item ); };
		size_t count = fixtures.size() + bodies.size() + particles.size();
		if ( weatherField )
			count -= std::count_if( particles.begin(), particles.end(), skip );
		if ( out.size() < count || count > capacity || particles.size() > capacity )
			throw std::length_error( "Particle submission" );
		auto& prev = data->page[current];
		current = 1 - current;
		auto& now = data->page[current];
		now.clear();
		now.offset = offset;
		now.origin = simulationOrigin;
		Counts drawn;
		size_t glass = count;
		auto prepare = [&]( uint64_t id, Material material ) {
			if ( !id || material == Material::None || material >= Material::Count )
				throw std::invalid_argument( "Missing particle identity" );
			const unsigned target = translucent( material ) ? unsigned( --glass ) : drawn.opaque++;
			const unsigned k = now.slot( id );
			if ( now.keys[k] )
				throw std::logic_error( "Repeated rendered physics id" );
			const unsigned rank = now.remember( k, id );
			if ( links.draw && ( id >> 60 ) != 6 )
				links.place( id, target );
			return Mark{ rank, target };
		};
		auto add = [&]( Mark mark, uint64_t id, Material material, V3 pos, V3 ext, V4 rot, V3 velocity,
						float wet, float opacity, bool box, float age = 0.f, bool falls = false ) {
			auto& record = out[mark.target];
			const unsigned old = prev.slot( id );
			const unsigned shape = unsigned( material ) * 2 + unsigned( box );
			const Pose pose{ pos + offset, ext, rot, shape, age };
			bool retained = !cut && prev.keys[old] == id && prev.poses[prev.position[old]].shape == shape;
			if ( retained ) {
				const auto delta = ( pos - ( prev.poses[prev.position[old]].centre - prev.offset ) ) +
								   ( simulationOrigin - prev.origin );
				retained = simd_length_squared( delta ) <=
						   std::max( 22500.f, 100.f * simd_length_squared( velocity ) );
			}
			const Pose& prior = retained ? prev.poses[prev.position[old]] : pose;
			const bool streak = falls || ( material == Material::Spray && age > 0 );
			const float interval = retained ? age - prior.age : 0.f;
			const float shutter = streak ? std::min( age, fall::sample.sampleSeconds ) : 0.f;
			const float exposure = interval > 0 ? std::min( 1.f, shutter / interval ) : 0.f;
			record = {
				simd_make_float4( pose.centre, float( material ) ),
				simd_make_float4( prior.centre, float( retained ) ),
				simd_make_float4( ext, opacity ),
				simd_make_float4( prior.extent, float( box ) ),
				rot,
				prior.rotation,
				V4{ shutter, exposure, falls && material == Material::Water ? fall::multiplicity : 1.f,
					translucent( material ) ? fall::sample.pixelMinRadius : float( marker::slot( id ) ) },
				simd_make_float4( velocity, wet ) };
			now.poses[mark.rank] = pose;
		};
		for ( const auto& c : fixtures )
			add( prepare( c.id, c.material ), c.id, c.material, c.positionCm, c.shape.halfCm, c.rotation,
				 c.velocityMps, 0, 1, c.shape.kind == Geometry::Box );
		for ( const auto& b : bodies )
			add( prepare( b.id, b.material ), b.id, b.material, b.positionCm, b.shape.halfCm, b.rotation,
				 b.velocityMps, b.wetness, 1, b.shape.kind == Geometry::Box );
		auto gather = [&]( const Particle& p, Mark mark ) {
			const float t = p.age / p.lifetime, r = p.radiusCm;
			V3 half{ r, r, r };
			V4 rot = p.rotation;
			float opacity = 1.f - std::clamp( ( t - .70f ) / .30f, 0.f, 1.f );
			if ( cloud( p.material ) ) {
				// Spread a packet without inventing more suspended matter.
				const float radius = ( 1.4f + 23.f * r ) * ( 1.f + 1.9f * t );
				half = V3{ 1, 1, .84f } * radius;
				opacity *= .67f / ( ( 1.f + 1.9f * t ) * ( 1.f + 1.9f * t ) * ( 1.f + 1.9f * t ) );
			} else if ( p.material == Material::Snow ) {
				half = V3{ 1.26f, 1.f, .62f } * r;
			} else if ( p.material == Material::Sleet ) {
				half = V3{ 1.f, .92f, 1.087f } * r;
			} else if ( liquid( p.material ) ) {
				if ( p.deposited )
					half = V3{ 2.6f, 2.23f, .1725f } * r;
				else
					half = aerosol::halfAxes( r, p.aspect );
			} else {
				const V3 shape = p.material == Material::Thread		? V3{ .39f, .38f, 3.53f }
								 : p.material == Material::Splinter ? V3{ .49f, .56f, 1.91f }
								 : p.material == Material::Spark	? V3{ .54f, .49f, 1.98f }
																	: V3{ .77f, 1.33f, .51f };
				half *= shape * std::min( 1.f, ( 1.f - t ) * 12.f );
			}
			add( mark, p.id, p.material, p.positionCm, half, rot, p.velocityMps,
				 liquid( p.material ) ? 1.f : 0.f, opacity,
				 !translucent( p.material ) || p.material == Material::Glass, p.age,
				 p.precipitation && ( p.material == Material::Water || p.material == Material::Spray ) );
		};
		if ( particles.size() < 2048 ) {
			for ( const auto& p : particles )
				if ( !skip( p ) )
					gather( p, prepare( p.id, p.material ) );
		} else {
			// The owner allocates dense history and disjoint output ranges in
			// producer order. Pure gather jobs read the last submitted frame.
			unsigned n = 0;
			for ( unsigned i = 0; i < particles.size(); ++i ) {
				const auto& p = particles[i];
				if ( skip( p ) )
					continue;
				data->indices[n++] = { prepare( p.id, p.material ), i };
			}
			if ( !jobs::parallelFor( n, 512, [&]( size_t i ) {
					 const auto address = data->indices[i];
					 gather( particles[address.index], address.mark );
				 } ) )
				throw std::runtime_error( "Interrupted trajectory packing" );
		}
		drawn.transparent = unsigned( count ) - drawn.opaque;
		return drawn;
	}
	Submission() = default;
	// A copied engine (input planning or a replay) starts its own history.
	Submission( const Submission& ) : Submission() {}
	Submission& operator=( const Submission& other ) {
		if ( this != &other )
			data->page[current].clear();
		return *this;
	}

private:
	struct Pose {
		V3 centre, extent;
		V4 rotation;
		unsigned shape;
		float age;
	};
	struct Mark {
		unsigned rank, target;
	};
	struct Address {
		Mark mark;
		unsigned index;
	};
	struct Table {
		static constexpr unsigned slots = std::bit_ceil( capacity * 2u );
		static_assert( capacity * 2 <= slots );
		V3 offset{}, origin{};
		std::array<uint64_t, slots> keys{};
		std::array<unsigned, slots> position;
		std::array<Pose, capacity> poses;
		// Avoid a full-capacity clear for an empty or sparse frame.
		std::array<unsigned, capacity> marked;
		unsigned used{};
		void clear() {
			if ( used > slots / 16 )
				keys.fill( 0 );
			else
				for ( unsigned i = 0; i < used; ++i )
					keys[marked[i]] = 0;
			used = 0;
		}
		unsigned remember( unsigned slotIndex, uint64_t id ) {
			const unsigned rank = used;
			position[slotIndex] = rank;
			marked[used++] = slotIndex;
			keys[slotIndex] = id;
			return rank;
		}
		unsigned slot( uint64_t id ) const {
			// Domain-six births are sequential. Keep their low counter bits
			// local in memory. Mix the high epoch before the counter wraps.
			constexpr auto bits = std::countr_zero( slots );
			const uint64_t salt = ( id >> ( bits - 1 ) ) * 0x9e3779b97f4a7c15ULL;
			unsigned i = ( id >> 60 ) == 6
							 ? ( ( unsigned( id ) << 1 ) ^ unsigned( salt >> ( 64 - bits ) ) ) & ( slots - 1 )
							 : unsigned( ( id * 0x9e3779b97f4a7c15ULL ) >> ( 64 - bits ) );
			while ( keys[i] && keys[i] != id )
				i = ( i + 1 ) & ( slots - 1 );
			return i;
		}
	};
	struct Pages {
		Table page[2];
		std::array<Address, capacity> indices;
	};
	std::unique_ptr<Pages> data = std::make_unique<Pages>();
	unsigned current = 0;
};
} // namespace orra::physics
