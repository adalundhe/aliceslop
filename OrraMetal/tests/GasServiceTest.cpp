#include "Game/Environment/GasService.hpp"
#include "Game/Environment/GasPlant.hpp"
#include <cassert>
#include <cstdio>
#include <map>
#include <set>
using namespace orra;
namespace {
using namespace gas;
using Transfer = fixture::Transfer;
Identity at( const City& city, uint32_t slot ) {
	const auto& f = city.placement.at( slot );
	return { f.owner, f.key };
}
struct Scene {
	City city;
	Registry world;
	Service service;
	void publish( V3 p ) {
		const auto old = service.view().revision;
		std::set<Identity> tagged;
		const bool changed = city.stream( p, [&]( const City::Parcel& parcel, const Mesh& m ) {
			if ( parcel.lod > 1 )
				return;
			for ( size_t j = 0; j < m.indices.size(); j += 3 ) {
				const Vertex& a = m.vertices.at( m.indices[j] );
				if ( !( a.uv.w < 0 && a.p.w == 45 ) )
					continue;
				for ( size_t k = 0; k < 3; ++k ) {
					const auto& b = m.vertices.at( m.indices[j + k] );
					assert( b.p.w == 45 && b.c.w >= 2 && b.uv.w == a.uv.w );
				}
				tagged.emplace( std::pair<uint64_t, uint64_t>{ parcel.slot, uint64_t( -a.uv.w ) } );
			}
		} );
		if ( !changed )
			return;
		service.stream( world, city );
		const auto view = service.view();
		assert( view.revision > old && view.gains.size() < city.lights.size() );
		std::set<Identity> names;
		const unsigned total = city.lights.size();
		uint32_t prev = 0;
		for ( auto sample : view.gains ) {
			assert( sample.slot < total && sample.slot + 1 > prev && sample.value >= 0 && sample.value <= 1 );
			prev = sample.slot + 1;
			const auto& c = city.placement[sample.slot];
			assert( c.transfer == Transfer::Dynamic && names.insert( at( city, sample.slot ) ).second );
			assert( serviceable( *city.fixtures[sample.slot], c ) );
			assert( world.alive( service.subscriber( at( city, sample.slot ) ) ) );
		}
		for ( auto& page : city.parcels() ) {
			const auto first = city.lightBegin( page );
			for ( uint32_t j = 0; j < city.lightCount( page ); ++j ) {
				const auto slot = first + j;
				assert( slot < total );
				if ( city.placement.at( slot ).transfer == Transfer::Static ) {
					assert( view.gain( slot ) == 1 );
					continue;
				}
				// The stream callback only receives new pages. On the first
				// load the set covers the whole active district.
				if ( !old )
					assert( tagged.contains( { page.slot, j + 1 } ) );
			}
		}
		assert( view.gain( total ) == 1 );
	}
	void advance( double elapsed ) { city.weatherFor( elapsed, world, service ); }
	uint32_t slot( Identity key ) const {
		for ( uint32_t i = 0; i < city.lights.size(); ++i )
			if ( at( city, i ) == key )
				return i;
		throw std::logic_error( "Absent fixture" );
	}
};
void exercise( V3 centre, int seconds ) {
	Scene s;
	s.city.startWeather( seconds );
	s.publish( centre );
	const auto& city = s.city;
	auto& plant = s.service;
	const auto lamps = plant.view();
	unsigned exposed = 0, covered = 0;
	Identity traveller{};
	float nearest = 1.e14f;
	for ( auto entry : lamps.gains ) {
		const auto point = city.lights[entry.slot].xyz;
		const auto& c = city.placement[entry.slot];
		const bool roof = city.shelteredAt( point );
		const auto d = simd_distance_squared( point, centre );
		if ( roof )
			++covered;
		else
			++exposed;
		if ( d < nearest ) {
			nearest = d;
			traveller = at( city, entry.slot );
		}
		if ( ( roof && covered < 3 ) || ( !roof && exposed < 3 ) || d < 6500 * 6500 )
			std::printf( "Source %u, %s, role %u, %.2f %.2f %.2f cm, gain %.5f, %016llx:%016llx\n", entry.slot,
						 roof ? "covered" : "exposed", unsigned( c.role ), point.x, point.y, point.z,
						 entry.value, static_cast<unsigned long long>( c.owner ),
						 static_cast<unsigned long long>( c.key ) );
	}
	assert( !lamps.gains.empty() );
	std::printf( "District %.0f %.0f s%d, %u exposed, %u covered, %zu fixed\n", centre.x, centre.y, seconds,
				 exposed, covered, city.lights.size() - lamps.gains.size() );
	const auto e = plant.subscriber( traveller );
	const auto local = s.slot( traveller );
	const auto saved = lamps.gain( local );
	assert( saved > 0 );
	const auto before = plant.digest();
	auto detached = e.send( Notice{ Order{ Order::Work::SetSupply, 1, 0 } } );
	const auto ok = detached.run( Context<Pressure>{ s.world, Pressure{} } );
	assert( ok && ok.value().gain == 0 && plant.digest() == before );
	const auto bad = detached.run( Context<Pressure>{ s.world, Pressure{ NAN, 0 } } );
	assert( !bad && std::get<Fault>( bad.error() ) == Fault::InvalidAir && plant.digest() == before );
	Order dial{ Order::Work::SetSupply, 1, .35f };
	const auto value = plant.order( s.world, traveller, dial, city.weatherDate() );
	assert( value && std::abs( value.value().gain - saved * .35f ) < .00001f && plant.digest() != before );
	const auto dim = plant.view().revision;
	for ( auto wrong :
		  { dial, Order{ Order::Work::LoseMantle, 2, NAN }, Order{ Order::Work::SetSupply, 3, -.1f } } ) {
		assert( !plant.order( s.world, traveller, wrong, city.weatherDate() ) );
		assert( plant.view().revision == dim );
	}
	for ( uint32_t i = 0; i < city.lights.size(); ++i ) {
		if ( city.placement[i].transfer == Transfer::Static ) {
			assert( !plant.order( s.world, at( city, i ), dial, city.weatherDate() ) );
			break;
		}
	}
	const auto dark =
		plant.order( s.world, traveller, Order{ Order::Work::LoseMantle, 2, 1 }, city.weatherDate() );
	assert( dark && dark.value().gain == 0 && plant.view().gain( local ) == 0 );
	s.publish( centre + V3{ 2500, 0, 0 } );
	assert( plant.subscriber( traveller ) == e && plant.view().gain( s.slot( traveller ) ) == 0 );
	s.publish( centre + V3{ 50000, 50000, 0 } );
	assert( !s.world.alive( e ) && !plant.subscriber( traveller ) );
	const auto dead = detached.run( Context<Pressure>{ s.world, Pressure{} } );
	assert( !dead && std::get<Delivery>( dead.error() ) == Delivery::Stale );
	s.publish( centre );
	assert( plant.view().gain( s.slot( traveller ) ) == 0 && plant.subscriber( traveller ) != e );
	assert( plant.order( s.world, traveller, Order{ Order::Work::Refit, 3, 0 }, city.weatherDate() ) );
	assert( plant.order( s.world, traveller, Order{ Order::Work::SetSupply, 4, 1 }, city.weatherDate() ) );
	assert( plant.view().gain( s.slot( traveller ) ) == saved && plant.digest() == before );
	if ( seconds )
		return;
	for ( unsigned k = 0; k < 60 * SimulationHz; ++k )
		s.advance( 1. / SimulationHz );
	assert( plant.view().gain( s.slot( traveller ) ) == 1 );
	const auto asleep = plant.deliveries(), revision = plant.view().revision;
	s.advance( .2 );
	s.advance( .1 );
	assert( asleep == plant.deliveries() && revision == plant.view().revision );
}
void calendar() {
	Scene sequence, skip;
	const V3 centre{};
	sequence.city.startWeather( 58 );
	skip.city.startWeather( 58 );
	sequence.publish( centre );
	skip.publish( centre );
	auto& service = sequence.service;
	auto initial = service.deliveries();
	uint64_t worst = 0;
	float low = 1;
	for ( int window = 0; window < 240; ++window ) {
		for ( int n = 0; n < 60; ++n ) {
			auto before = service.deliveries();
			sequence.advance( 1. / SimulationHz );
			worst = std::max( worst, service.deliveries() - before );
		}
		skip.advance( 59. / SimulationHz );
		skip.advance( 1. / SimulationHz );
		assert( sequence.city.weatherDate() == skip.city.weatherDate() );
		assert( sequence.service.digest() == skip.service.digest() );
		for ( auto e : service.view().gains ) {
			assert( e.value == skip.service.view().gain( e.slot ) );
			low = std::min( low, e.value );
		}
	}
	assert( low < .985f && low > .5f && worst < service.view().gains.size() );
	assert( service.deliveries() - initial < service.view().gains.size() * SimulationHz * 4 );
	std::printf(
		"120 s, %llu service deliveries, lowest %.4f, busiest arrival %llu, %zu heads, 240 matching skips\n",
		static_cast<unsigned long long>( service.deliveries() - initial ), low,
		static_cast<unsigned long long>( worst ), service.view().gains.size() );
	const auto now = sequence.city.weatherDate();
	sequence.advance( weather::Sky::daySeconds );
	sequence.advance( 1. / SimulationHz );
	assert( sequence.city.weatherDate() == now + 1 + weather::Sky::daySeconds * SimulationHz );
	assert( sequence.service.digest() == skip.service.digest() );
}
void probe() {
	Scene s;
	s.city.startWeather( 0 );
	s.publish( V3{} );
	for ( const auto& g : s.service.view().gains ) {
		const auto target = s.city.lights[g.slot].xyz;
		const V3 eye = target + V3{ 65, 14, -20 };
		const float lit = s.city.gasAtEye( eye, target - eye );
		auto key = at( s.city, g.slot );
		assert( s.service.order( s.world, key, Order{ Order::Work::SetSupply, 1, 0 }, 0 ) );
		const float dark = s.city.gasAtEye( eye, target - eye, s.service.view() );
		if ( lit - dark > .2f ) {
			std::printf( "Eye witness %u %.4f to %.4f, other sources unchanged\n", g.slot, lit, dark );
			return;
		}
		assert( s.service.order( s.world, key, Order{ Order::Work::SetSupply, 2, 1 }, 0 ) );
	}
	assert( false );
}
} // namespace
int main() {
	exercise( V3{}, 0 );
	exercise( V3{ 10545, 2470, 0 }, 104 );
	exercise( V3{ -22195, -11745, 0 }, 159 );
	calendar();
	probe();
}
