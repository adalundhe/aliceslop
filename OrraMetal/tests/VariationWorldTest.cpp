#include "Game/City/City.hpp"
#include "Game/Characters/Garments/Fittings.hpp"
#include "Game/City/WorldAddress.hpp"
#include "Game/City/WorldVariation.hpp"
#include "Game/City/VariationEffects.hpp"
#include "Game/Wildlife/RockDoves.hpp"
#include "Game/City/YewWind.hpp"
#include <cassert>
#include <cstdio>
#include <set>
#include <map>
#include <array>
using namespace orra;
using namespace orra::environment;
int main() {
	constexpr V3 origin{ -5000, 0, 0 };
	const V3 foot{ 1505, 1500, 0 };
	auto a = Address::local( origin, foot );
	assert( a != Address::local( origin, foot, 1 ) && a != Address::local( V3{}, foot ) && a.key );
	auto family = resources::Fittings::BrazierNear.uuid;
	auto sample = Variation::at( family, StaticTile::source.data.seed, a.owner, a.key );
	auto place = orra::Placement{ StaticTile::source.data.seed, a.owner, a.key };
	Registry registry;
	auto e = registry.create();
	assert( registry.attach<orra::Placement>( e, place ) );
	auto q = variationFor( e, family );
	auto ask = [&] { return q.run( Context<fx::Unit>{ registry, fx::Unit{} } ); };
	assert( ask() && ask().value().word( 0x201 ) == sample.word( 0x201 ) );
	registry.destroy( e );
	assert( !ask() );
	// One unique address per 50 m page, independent of worker order.
	std::set<uint64_t> owners;
	std::array<unsigned, 9> histogram{};
	float lo = 1, hi = 0;
	for ( int y = -150; y < 150; ++y )
		for ( int x = -200; x < 200; ++x ) {
			auto cell = Address::local( V3{ float( x * 5000 ), float( y * 5000 ), 0 }, foot );
			assert( owners.insert( cell.owner ).second );
			auto variant = Variation::at( family, place.seed, cell.owner, cell.key );
			auto story = Upkeep::existing( variant );
			const auto first = Stock::choose( variant );
			++histogram.at( story.lost );
			lo = std::min( lo, first.warmth );
			hi = std::max( hi, first.warmth );
			assert( story.deposit == Upkeep::existing( variant ).deposit );
		}
	for ( auto n : histogram )
		assert( n > 2500 );
	assert( histogram[0] > 86000 && histogram[0] < 94000 && lo < .001f && hi > .999f );
	auto& kit = foundry::library();
	for ( auto& design : resources::Fittings::all ) {
		const auto& m = kit.lookup( design );
		for ( unsigned id = 1; id <= 8; ++id ) {
			auto part = kit.part( design, id );
			unsigned removed = 0;
			for ( unsigned i = 0; i < m.indices.size(); i += 3 ) {
				auto group = unsigned( m.vertices.at( m.indices[i] ).uv.z );
				for ( unsigned j = 0; j < 3; ++j ) {
					auto k = m.indices[i + j];
					assert( group == unsigned( m.vertices[k].uv.z ) );
					if ( group == id ) {
						++removed;
						assert( k >= part.end - part.count && k < part.end );
					} else
						assert( ( k >= part.end ? k - part.count : k ) < m.vertices.size() - part.count );
				}
			}
			if ( &design == &resources::Fittings::BrazierNear || &design == &resources::Fittings::LampNear ||
				 &design == &resources::Fittings::BouquetNear ||
				 &design == &resources::Fittings::MasonbayNear || &design == &resources::Fittings::WellNear ||
				 &design == &resources::Fittings::OperculumNear ||
				 &design == &resources::Fittings::OperculumStreet ||
				 &design == &resources::Fittings::ScupperNear ||
				 &design == &resources::Fittings::ScupperStreet ||
				 &design == &resources::Fittings::PorterNear || &design == &resources::Fittings::PorterStreet ||
				 &design == &resources::Fittings::CapstanNear ||
				 &design == &resources::Fittings::CapstanStreet )
				assert( removed && part.count );
		}
	}
	City city;
	using Key = std::pair<uint64_t, uint64_t>;
	using Test = std::map<Key, std::pair<float, fixture::Role>>;
	unsigned tags = 0;
	auto collect = [&]( V3 c ) {
		city.stream( c, [&]( const City::Parcel& p, const Mesh& m ) {
			for ( unsigned i = 0; i < m.indices.size(); i += 3 ) {
				const auto& v = m.vertices.at( m.indices[i] );
				if ( v.p.w != 45 || v.uv.w >= 0 )
					continue;
				assert( v.c.w >= 2 && -v.uv.w == std::floor( -v.uv.w ) && -v.uv.w <= city.lightCount( p ) );
				for ( unsigned k = 1; k < 3; ++k )
					assert( m.vertices.at( m.indices[i + k] ).uv.w == v.uv.w );
				++tags;
			}
		} );
		assert( city.placement.size() == city.lights.size() && city.fixtures.size() == city.lights.size() );
		size_t current = 0;
		Test result;
		for ( const auto& p : city.parcels() ) {
			assert( city.lightBegin( p ) == current );
			for ( unsigned i = 0; i < city.lightCount( p ); ++i, ++current ) {
				const auto& l = city.placement.at( current );
				assert( l.key && std::abs( simd_length( l.axis ) - 1 ) < 1e-5f );
				assert(
					result
						.emplace( Key{ l.owner, l.key }, std::pair{ float( city.lights[current].w ), l.role } )
						.second );
			}
		}
		assert( current == city.lights.size() );
		return result;
	};
	auto base = collect( V3{} );
	assert( tags > 0 && base.size() == 138 );
	auto shift = collect( V3{ -1251, -1251, 0 } );
	size_t common = 0;
	for ( auto [key, pool] : base )
		if ( shift.contains( key ) ) {
			++common;
			assert( pool == shift.at( key ) );
		}
	assert( common > 5 );
	collect( V3{ -485500, 147500, 0 } );
	assert( collect( V3{} ) == base );
	// Both an existing tree's rigid canopy and its moving tips read the same root.
	const auto tree = yew::Tree::at( V3{ 99, 125, 0 } );
	const auto other = yew::Tree::at( V3{ 98, 125, 0 } );
	assert( tree.tile == other.tile && tree.traits().word( 1 ) != other.traits().word( 1 ) );
	const yew::Crown crown( tree );
	assert( crown.site.variant.flexibility == yew::Tree::Habit::choose( tree.traits() ).flexibility );
	doves::Flock flock;
	doves::Dove b;
	b.id = 1;
	b.site = { V3{ -150, 0, 0 }, V3{ 0, 0, 0 }, V3{ 150, 0, 0 } };
	b.from = doves::West;
	b.to = doves::Grain;
	b.duration = 60;
	b.age = b.duration + b.settings.liftTicks + b.settings.settleTicks - 1;
	flock.place( registry, 0, b );
	auto bird = flock.birds[0];
	auto old = registry.get<doves::Memory>( bird )->instance;
	auto plan = bird.send( doves::Observe{ V3{ 0, 0, -1000 }, 0, 3 } );
	const doves::Air air{ city };
	const auto res = plan.run( Context<doves::Air>{ registry, air } );
	assert( res && res.value().next );
	const auto& next = *res.value().next;
	assert( next.mutation.landings == 1 && next.mutation.soil > 0 );
	assert( next.variant.scale == old.variant.scale && next.base == old.base );
	assert( registry.get<doves::Memory>( bird )->instance.mutation.landings == 0 );
	assert( registry.replace<doves::Memory>( bird, doves::Memory{ next } ) );
	assert( registry.get<doves::Memory>( bird )->instance.mutation.landings == 1 );
	std::printf(
		"%zu addresses. %u intact. %u tagged lamp triangles. %zu shared fixtures. Landing soil %.3f.\n",
		owners.size(), histogram[0], tags, common, next.mutation.soil );
}
