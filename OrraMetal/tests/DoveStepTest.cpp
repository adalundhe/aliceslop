#include "Game/Wildlife/DovePose.hpp"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace orra;
using namespace orra::doves;
namespace {
const auto& species = resources::Bird::RockDove.data;
const Visibility full( matrix_identity_float4x4 );
V3 point( const M4& m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 1 ) ).xyz;
}

// Exercise the draw callback, including the frame on each side of a
// split and a renderer rebase. Previous positions stay in prior space.
struct View {
	Registry world;
	Flock flock;
	doves::History history;
	std::vector<V3> previous;
	std::array<V3, 2> toes{};
	std::array<bool, 2> planted{};
	unsigned lifted[2]{}, costly = 0;
	float slip = 0, low = 1000;

	void check( const Mesh& mesh, uint32_t wing, Dove b, float scale, V3 origin ) {
		if ( !flock.birds[0] )
			flock.place( world, 0, b );
		auto memory = *world.get<Memory>( flock.birds[0] );
		memory.instance.state = b;
		memory.instance.variant.scale = scale;
		assert( world.replace<Memory>( flock.birds[0], memory ) );
		history.prepare( world, flock, origin, false );
		const auto& pose = history.entries[0].now;
		const bool valid = !previous.empty();
		assert( history.entries[0].valid == valid );
		if ( !valid )
			previous.resize( mesh.indices.size() );
		unsigned count = 0, draws = 0;
		const auto draw = [&]( const Object& packet, uint32_t first, uint32_t n ) {
			assert( first == count && first + n <= mesh.indices.size() && n );
			count += n;
			++draws;
			std::array<M4, 4> now{}, old{};
			for ( unsigned j = 0; j < 4; ++j ) {
				now[j] = simd_mul( packet.model, packet.joints.now[j] );
				old[j] = simd_mul( packet.prior, packet.joints.prev[j] );
			}
			for ( unsigned i = first; i < first + n; ++i ) {
				const auto& v = mesh.vertices.at( mesh.indices.at( i ) );
				const auto index = unsigned( v.uv.w ) - 1;
				const auto p = point( now.at( index ), v.p.xyz );
				assert( std::isfinite( simd_length_squared( p ) ) );
				if ( valid )
					assert( simd_distance( previous[i], point( old.at( index ), v.p.xyz ) ) < .001f );
				previous[i] = p;
				low = std::min( low, float( p.z ) );
				assert( p.z > -.01f );
			}
		};
		history.submit( full, true, true, wing, uint32_t( mesh.indices.size() ), draw );
		assert( count == mesh.indices.size() && ( draws == 2 || draws == 8 ) );
		if ( draws == 8 )
			++costly;
		assert( draws == ( pose.separated || history.entries[0].previous.separated ? 8u : 2u ) );
		unsigned stance = 0;
		for ( unsigned i = 0; i < 2; ++i ) {
			const auto a = pose.limb( i * 3 ), h = pose.limb( i * 3 + 1 ), foot = pose.limb( i * 3 + 2 );
			const float side = i ? 1.f : -1.f;
			const V3 heel = Plumage::heel( side ), ankle = Plumage::hock( side );
			assert( simd_distance( point( a, ankle ), point( h, ankle ) ) < .002f );
			assert( simd_distance( point( h, heel ), point( foot, heel ) ) < .002f );
			const V3 tip = point( pose.model, point( foot, heel + V3{ 3.36f, 0, 0 } ) ) + origin;
			const bool contact = b.altitude() == 0 && std::abs( tip.z - heel.z * scale ) < .0001f;
			if ( contact && planted[i] )
				slip = std::max( slip, simd_distance( tip, toes[i] ) );
			stance += contact;
			lifted[i] += !contact && !b.active();
			planted[i] = contact;
			toes[i] = tip;
		}
		assert( b.altitude() > 0 || stance >= 1 );
	}
};

Dove mark( City& city, unsigned i ) {
	Dove b{};
	Habitat::layout( b, 0, 0, i );
	if ( i )
		assert( Habitat::crossing( city, b, 0, 0, i ) );
	else
		assert( Habitat::clear( city, b ) );
	b.heading = i ? -.89f : .28f;
	b.id = 2 * Habitat::address( 0, 0 ) + i + 1;
	return b;
}

void walk( City& city, const Mesh& mesh, uint32_t wing, unsigned member, bool reverse, bool cut ) {
	auto b = mark( city, member );
	const V3 grain = b.site[Grain], axis{ reverse ? -1.f : 1.f, 0, 0 };
	if ( reverse )
		b.heading += doves::pi;
	const auto scale = member ? .96f : 1.04f;
	View view;
	const V3 start = grain - axis * 415.f;
	V3 feet = start;
	int first = -1;
	float notice = 0;
	for ( int i = 0; i < 130; ++i ) {
		if ( i > 0 && i <= 24 )
			feet = start + axis * ( 118.f * i * SimulationTick );
		const auto before = b;
		if ( cut && i == 51 )
			feet = grain - axis * 80.f;
		b.advance( city, feet, i > 0 && i <= 24 ? 118.f : 0.f, species );
		if ( first < 0 && b.stepping() ) {
			first = i;
			notice = simd_distance( feet.xy, before.root().xy );
		}
		assert( std::abs( std::remainder( b.yaw() - before.yaw(), 2 * doves::pi ) ) < .075f );
		if ( cut && i == 51 ) {
			assert( b.active() && !b.age && b.stepping() && b.yaw() == before.yaw() );
			assert( simd_all( before.root() == b.root() ) );
		}
		if ( !cut || i < 51 )
			assert( !b.active() );
		view.check( mesh, wing, b, scale, i < 32 ? V3{} : V3{ 2500, -2500, 0 } );
		if ( i == 20 && !reverse ) {
			auto translated = b;
			const V3 shift{ 950000, -730000, 0 };
			for ( auto& p : translated.site )
				p += shift;
			translated.retreat.originCm += shift.x;
			assert( simd_distance( translated.root( shift ), b.root() ) < .001f );
		}
	}
	assert( first > 0 && first <= 24 && view.slip < .003f && view.lifted[0] && view.lifted[1] );
	if ( !cut ) {
		assert( !b.stepping() && b.retreat.sample == b.retreatTicks() && view.costly == b.retreatTicks() );
		assert( simd_distance( b.root(), grain + axis * ( 2 * b.settings.retreatStepCm ) ) < .001f );
		for ( int i = 0; i < 600; ++i )
			b.advance( city, feet, 0, species );
		assert( simd_distance( b.root(), grain + axis * ( 2 * b.settings.retreatStepCm ) ) < .001f &&
				!b.active() );
	}
	std::printf( "Dove %u direction %+.0f first %d at %.2f cm interrupted %d toe lift %u/%u slip %.5f cm min Z "
				 "%.5f extra draw frames %u\n",
				 b.id, axis.x, first, notice, int( cut ), view.lifted[0], view.lifted[1], view.slip, view.low,
				 view.costly );
}

void pace( City& city ) {
	const auto base = mark( city, 0 );
	const auto spot = base.site[Grain];
	auto run = base, away = base, blocked = base, hidden = base;
	City absent;
	for ( int i = 0; i <= 40; ++i ) {
		const V3 near = spot - V3{ 416.f - i, 0, 0 };
		away.advance( city, spot - V3{ 370.f + i, 0, 0 }, 118, species );
		blocked.advance( absent, near, 118, species );
		hidden.advance( city, near - V3{ 0, 0, 500 }, 118, species );
		assert( !away.retreat.sample && !blocked.retreat.sample && !hidden.retreat.sample );
	}
	const float alarm = species.startleCm + 500 * species.speedLeadSeconds + float( run.id % 16 );
	for ( int i = 0; i <= 25; ++i ) {
		const float d = alarm + 112.f - i * 4.5f;
		run.advance( city, spot - V3{ d, 0, 0 }, 540, species );
		assert( !run.retreat.sample && run.active() == ( d < alarm ) );
	}
	assert( run.to == East && run.age == 0 );
	std::printf( "Fast pass at %.1f cm, no preparatory step, full takeoff\n", alarm - .5f );
}
} // namespace

int main() {
	Mesh mesh;
	Plumage plumage;
	plumage.build( mesh );
	City city;
	city.startWeather( 0 );
	city.stream( V3{} );
	pace( city );
	for ( unsigned i : { 0u, 1u } ) {
		walk( city, mesh, plumage.wingStart, i, false, false );
		walk( city, mesh, plumage.wingStart, i, true, false );
		walk( city, mesh, plumage.wingStart, i, false, true );
	}
}
