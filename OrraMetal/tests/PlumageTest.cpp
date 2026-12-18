#include "Game/Wildlife/DovePose.hpp"
#include <array>
#include <cassert>
#include <cstdio>

using namespace orra;
using namespace orra::doves;
namespace {
V3 point( const M4& m, V3 v ) {
	return simd_mul( m, simd_make_float4( v, 1 ) ).xyz;
}
const auto& species = resources::Bird::RockDove.data;

struct Shape {
	Mesh mesh;
	Plumage coat;
	uint32_t firstWing = 0;
	Shape() {
		coat.build( mesh );
		firstWing = mesh.indices.at( coat.wingStart );
		const auto start = coat.wingStart;
		assert( mesh.vertices.size() <= 5000 && mesh.indices.size() <= 14000 );
		float worst = 1, tip = 0, mid = 0, above = 0, below = 0;
		unsigned outer = 0, inner = 0, dorsal = 0, ventral = 0;
		for ( unsigned i = 0; i < mesh.vertices.size(); ++i ) {
			const auto& a = mesh.vertices[i];
			assert( a.c.w == 0 && a.p.w == Plumage::material );
			if ( i < firstWing && a.uv.w == 4 && a.n.w == .64f ) {
				if ( a.p.x < -16.8f ) {
					tip += a.c.y;
					++outer;
				}
				if ( a.p.x > -12 && a.p.x < -9.5f ) {
					mid += a.c.y;
					++inner;
				}
			}
			if ( i < firstWing || a.uv.w != 1 || a.p.x < -3.f )
				continue;
			if ( a.n.w == .64f && a.n.z > .8f ) {
				above += a.c.y;
				++dorsal;
			}
			if ( a.n.w == .71f && a.n.z < -.8f ) {
				below += a.c.y;
				++ventral;
			}
		}
		assert( outer && inner && tip / outer < .3f * mid / inner );
		assert( dorsal && ventral && below / ventral > above / dorsal );
		for ( size_t i = start; i < mesh.indices.size(); i += 3 ) {
			const auto& a = mesh.vertices.at( mesh.indices.at( i ) );
			if ( a.n.w != .64f && a.n.w != .71f )
				continue;
			const auto& b = mesh.vertices.at( mesh.indices.at( i + 1 ) );
			const auto& c = mesh.vertices.at( mesh.indices.at( i + 2 ) );
			const V3 face = simd_normalize( simd_cross( b.p.xyz - a.p.xyz, c.p.xyz - a.p.xyz ) );
			const std::array<V3, 3> normals{ a.n.xyz, b.n.xyz, c.n.xyz };
			for ( V3 normal : normals ) {
				const float match = simd_dot( face, normal );
				assert( match > .8f );
				worst = std::min( worst, match );
			}
		}
		std::printf(
			"Plumage %zu vertices %zu triangles, worst wing normal %.3f, terminal/mid %.3f, under/top %.3f\n",
			mesh.vertices.size(), mesh.indices.size() / 3, worst, tip * inner / ( mid * outer ),
			below * dorsal / ( above * ventral ) );
	}

	// A backwards view exposes the highest surface of the rising crop.
	// Check the *lower* of the two irises against it, in local centimetres.
	float exposed( const doves::Pose& pose ) const {
		float back = -100;
		for ( uint32_t i = 0; i < firstWing; ++i ) {
			const auto& v = mesh.vertices[i];
			if ( v.uv.w == 1 )
				back = std::max( back, float( point( pose.link[0], v.p.xyz ).z ) );
		}
		float eye = 100;
		for ( float side : { -1.f, 1.f } )
			eye = std::min( eye, float( point( pose.link[1], V3{ 9, side * 2.52f, 19.6f } ).z ) );
		return eye - back;
	}

	void continuity( const doves::Pose& a, const doves::Pose& b, bool sameHead ) const {
		for ( uint32_t i = 0; i < mesh.vertices.size(); ++i ) {
			const auto& v = mesh.vertices[i];
			const unsigned link = unsigned( v.uv.w ) - 1 + ( i >= firstWing ? 4 : 0 );
			const V3 p = point( a.model, point( a.link[link], v.p.xyz ) );
			const V3 q = point( b.model, point( b.link[link], v.p.xyz ) );
			assert( simd_distance( p, q ) < ( !sameHead && link == 1 ? .6f : .002f ) );
		}
	}

	void flight( City& city, Dove bird, Station end, float scale ) const {
		const V3 origin = bird.site[end];
		const auto initial = doves::Pose::at( bird, origin );
		bird.go( end, -4 );
		continuity( initial, doves::Pose::at( bird, origin ), true );
		const unsigned contact = bird.duration + unsigned( bird.settings.liftTicks );
		float visible = 100, padError = 0, ahead = -100;
		unsigned settled = 0;
		for ( unsigned age = 0; age < contact + unsigned( bird.settings.settleTicks ); ++age ) {
			assert( bird.active() && age == bird.age );
			auto pose = doves::Pose::at( bird, origin );
			if ( age + 26 >= contact && age <= contact ) {
				visible = std::min( visible, exposed( pose ) );
				assert( visible > .6f );
				if ( age + 26 == contact ) {
					auto buried = pose;
					buried.link[1].columns[3].z -= 8.f;
					assert( exposed( buried ) < 0 );
				}
			}
			const auto pad = Plumage::heel( 1 );
			if ( age + 16 >= contact && age < contact )
				ahead = std::max( ahead, float( point( pose.link[2], pad ).x - pad.x ) );
			auto view = pose.model;
			for ( int i = 0; i < 3; ++i )
				view.columns[i] *= scale;
			const auto shank = simd_mul( view, pose.link[2] );
			float feet[2] = { 1000, 1000 };
			for ( uint32_t i = 0; i < firstWing; ++i ) {
				const auto& v = mesh.vertices[i];
				if ( v.uv.w != 3 )
					continue;
				const unsigned side = v.p.y > 0;
				const V3 p = point( shank, v.p.xyz );
				feet[side] = std::min( feet[side], float( p.z ) );
			}
			for ( float z : feet ) {
				if ( age <= unsigned( bird.settings.liftTicks ) || age >= contact )
					padError = std::max( padError, std::abs( z ) );
				else
					assert( z > 0 );
			}
			if ( age >= contact ) {
				assert( simd_all( pose.model.columns[3].xyz == V3{} ) );
				++settled;
			}
			bird.advance( city, origin - V3{ 0, 0, 512 }, 0, species );
			if ( !bird.active() )
				continuity( pose, doves::Pose::at( bird, origin ), false );
		}
		assert( !bird.active() && bird.from == end && settled == unsigned( bird.settings.settleTicks ) &&
				padError < .001f && ahead > .6f );
		std::printf(
			"Bird %u end %u ticks %u toe Z error %.5f cm forward %.2f cm lower eye above back %.2f cm\n",
			bird.id, unsigned( end ), contact, padError, ahead, visible );
	}
};

void bindings( City& city, const Shape& body ) {
	Registry world;
	Flock flock;
	const V3 start{ 2 * City::block + 545, 2470, 0 };
	city.startWeather( 2180 );
	city.stream( start );
	flock.locate( world, city, start );
	for ( unsigned i : { 0u, 1u } ) {
		const auto bird = flock.state( world, i );
		assert( bird.north() && !bird.active() );
		auto entered = bird;
		entered.advance( city, start, 0, species );
		std::printf( "Quay start bird %u distance %.2f cm immediate launch %d\n", bird.id,
					 simd_distance( start.xy, bird.root().xy ), int( entered.active() ) );
		body.flight( city, bird, East, .96f );
		body.flight( city, bird, West, 1.04f );
	}
	// Force known wear through the real component and colour callback.
	// Every wrist-relative underside was falsely eligible for foot soil.
	auto worn = *world.get<Memory>( flock.birds[0] );
	worn.instance.mutation.soil = .85f;
	assert( world.replace<Memory>( flock.birds[0], worn ) );
	doves::History history;
	history.prepare( world, flock, start, false );
	const Visibility full( matrix_identity_float4x4 );
	for ( bool colour : { false, true } ) {
		unsigned legs = 0, wings = 0;
		history.submit( full, true, colour, body.coat.wingStart, uint32_t( body.mesh.indices.size() ),
						[&]( const Object& packet, uint32_t first, uint32_t ) {
							assert( packet.joints.info.y == -1 && packet.joints.response.y > 0 );
							if ( first == body.coat.wingStart ) {
								assert( packet.joints.response.w == 0.f );
								++wings;
							} else if ( packet.joints.response.w == .85f )
								++legs;
						} );
		assert( legs == 1 && wings == flock.count && history.entries[0].seen == colour );
	}
}
} // namespace

int main() {
	const Shape shape;
	City city;
	bindings( city, shape );
	city.startWeather( 0 );
	city.stream( V3{} );
	Dove street{};
	Habitat::layout( street, 0, 0, 0 );
	street.id = 2 * Habitat::address( 0, 0 ) + 1;
	street.heading = .28f;
	assert( Habitat::clear( city, street ) );
	shape.flight( city, street, East, 1.f );
}
