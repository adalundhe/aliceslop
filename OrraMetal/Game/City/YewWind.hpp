#pragma once
#include "Game/City/City.hpp"
#include "Game/City/VariationEffects.hpp"
#include "Game/Graphs/Generated/Canopy.hpp"
#include "Resources/Generated/Yew.hpp"
#include "Game/Runtime/Shared.h"
#include "Game/Runtime/Visibility.hpp"
#include "Game/City/Yew.hpp"
#include <algorithm>
#include <optional>

namespace orra::yew {
struct Crown;
struct Wind {
	using Receivers = Components<Crown>;
	using Reply = std::array<M4, 4>;
	enum class Error { InvalidAir, InvalidResponse };
	using Services = weather::Sky;
	Reply initial() const { return {}; }
};

// Static wood never receives a message. Evaluate the instantaneous bend
// of four flexible sprays from one local gust. No oscillator or local clock.
struct Crown {
	struct State {
		V3 world;
		std::array<Tree::Bud, 4> buds;
		V3 airAt{};
	};
	Instance<resources::Yew::Data, State, Tree::Habit, Tree::Winter> site;
	explicit Crown( const Tree& tree ) : Crown( tree, tree.traits() ) {}
	Crown( const Tree& tree, const Variation& v )
		: site{ tree.base, { tree.world, {} }, Tree::Habit::choose( v ), Tree::Winter::prior( v ) } {
		site.state.airAt = tree.world;
		for ( unsigned k = 0; k < site.state.buds.size(); ++k ) {
			site.state.buds[k] = tree.bud( k );
			if ( tree.plane() )
				site.state.airAt += .25f * site.state.buds[k].pivot;
		}
	}
	auto receive( const Wind&, const Wind::Reply& ) const {
		return fx::defer<Wind::Reply, Wind::Error, Wind::Services>( [plant = site]( const weather::Sky& sky ) {
			using Result = fx::Result<Wind::Reply, Wind::Error>;
			if ( !plant.base )
				return Result::failure( Wind::Error::InvalidResponse );
			const auto& response = plant.base->data;
			if ( !( response.maxBendRadians >= 0 && response.maxBendRadians <= .25f &&
					response.stillAirMps >= 0 && std::isfinite( response.stillAirMps ) &&
					response.inverseGustSpeedSecondsPerMetre > 0 &&
					std::isfinite( response.inverseGustSpeedSecondsPerMetre ) ) )
				return Result::failure( Wind::Error::InvalidResponse );
			const V3 air = sky.outside( plant.state.airAt ).windMps;
			if ( !std::isfinite( simd_length_squared( air ) ) )
				return Result::failure( Wind::Error::InvalidAir );
			Wind::Reply links;
			for ( unsigned k = 0; k < links.size(); ++k ) {
				const auto& bud = plant.state.buds[k];
				const V3 torque = simd_cross( simd_normalize( bud.reach ), air );
				const float retention =
					k == plant.mutation.wornLeader ? 1.f - .16f * plant.mutation.bronze : 1.f;
				const float speed = simd_length( torque ) * plant.variant.flexibility * retention;
				if ( !std::isfinite( speed ) )
					return Result::failure( Wind::Error::InvalidAir );
				const float angle = graph::Canopy::evaluate( { speed, response.maxBendRadians,
															   response.inverseGustSpeedSecondsPerMetre,
															   response.stillAirMps } )
										.angleRadians;
				if ( !( angle >= 0.f && angle <= response.maxBendRadians ) )
					return Result::failure( Wind::Error::InvalidResponse );
				auto& link = links[k];
				link = matrix_identity_float4x4;
				if ( angle > 0.f && speed > 0.f ) {
					link = simd_matrix4x4( simd_quaternion( angle, simd_normalize( torque ) ) );
					link.columns[3] -= simd_mul( link, simd_make_float4( bud.pivot, 0 ) );
					link.columns[3].xyz += bud.pivot;
				}
			}
			return Result::success( links );
		} );
	}
};

// Keep one GPU batch for each resident near tree, including the previous
// streaming window. Only active trees retain component addresses.
template <class Batch> class Grove {
	struct Plant {
		Tree tree;
		Batch batch;
		Entity entity{};
		bool active = false, seen = false;
		std::optional<uint64_t> revision{};
		Object object{};
	};
	std::vector<Plant> plants;

public:
	template <class Upload> void stream( Registry& world, const City& city, Upload upload ) {
		for ( auto& p : plants )
			p.active = false;
		auto activate = [&]( const Tree& tree ) {
			auto it = std::find_if( plants.begin(), plants.end(), [&]( const Plant& p ) {
				return p.tree.tile == tree.tile && p.tree.base == tree.base &&
					   p.tree.rootKey() == tree.rootKey();
			} );
			if ( it == plants.end() ) {
				plants.push_back( { tree, upload( tree ) } );
				it = plants.end() - 1;
			}
			it->active = true;
			if ( !it->entity ) {
				it->entity = world.create();
				const Placement root{ StaticTile::source.data.seed, tree.tile.index(), tree.rootKey() };
				if ( !world.attach<Placement>( it->entity, root ) )
					throw std::logic_error( "Unbound tree" );
				auto sampled =
					variationFor( it->entity, tree.base->uuid ).run( Context<fx::Unit>{ world, fx::Unit{} } );
				if ( !sampled || !world.attach<Crown>( it->entity, Crown( tree, sampled.value() ) ) )
					throw std::logic_error( "Unable to seat tree" );
			}
		};
		for ( const auto& parcel : city.parcels() ) {
			if ( parcel.lod )
				continue;
			const V3 base{ parcel.x * City::block, parcel.y * City::block, 0 };
			if ( City::landUse( parcel.x, parcel.y ) == City::Use::Cemetery ) {
				for ( float side : { -1.f, 1.f } )
					for ( float row : { -1.f, 1.f } )
						activate( Tree::at( base + Tree::foot( side, row ) ) );
			} else if ( auto tree = Tree::avenue( base, City::forecourt( parcel.x, parcel.y ) ) )
				activate( *tree );
		}
		// Reuse only the mesh on reversal. Retire addresses on departure.
		std::erase_if( plants, []( const Plant& p ) { return !p.active && !p.entity; } );
		for ( auto& p : plants )
			if ( !p.active ) {
				if ( !world.destroy( p.entity ) )
					throw std::logic_error( "Lost tree on eviction" );
				p.entity = {};
				p.seen = false;
				p.revision.reset();
			}
	}

	// Render history only. Coalesce intervening weather changes into the
	// latest sample and skip unsent work during stationary conditions.
	void prepare( const Registry& world, const City& city, V3 origin, bool cut ) {
		for ( auto& p : plants ) {
			if ( !p.active )
				continue;
			const auto* crown = world.get<Crown>( p.entity );
			if ( !crown )
				throw std::logic_error( "Missing tree component" );
			auto& o = p.object;
			const bool prior = p.seen && !cut;
			p.seen = false;
			o.state = { 2, 0, float( prior ), 0 };
			o.joints.info = { 4, -1, 0, 0 };
			o.prior = o.model;
			o.model = matrix_identity_float4x4;
			o.model.columns[3] = simd_make_float4( crown->site.state.world - origin, 1 );
			if ( !prior )
				o.prior = o.model;
			std::copy_n( o.joints.now, 4, o.joints.prev );
			if ( p.revision != city.weatherRevision() ) {
				const auto reply = p.entity.send( Wind{} ).run( Context<weather::Sky>{ world, city.sky } );
				if ( !reply )
					throw std::logic_error( "Tree wind delivery failed" );
				std::copy_n( reply.value().begin(), 4, o.joints.now );
				p.revision = city.weatherRevision();
			}
			if ( !prior )
				std::copy_n( o.joints.now, 4, o.joints.prev );
		}
	}
	template <class Draw> void submit( const Visibility& volume, bool full, bool colour, Draw draw ) {
		for ( auto& p : plants ) {
			if ( !p.active )
				continue;
			const V3 root = p.object.model.columns[3].xyz;
			const V3 low = p.tree.plane() ? V3{ -300, -300, 590 } : V3{ -185, -185, 400 };
			const V3 high = p.tree.plane() ? V3{ 300, 300, 1250 } : V3{ 185, 185, 880 };
			if ( !full && !volume.intersects( root + low, root + high ) )
				continue;
			if ( colour )
				p.seen = true;
			draw( std::as_const( p.object ), std::as_const( p.batch ) );
		}
	}
};
} // namespace orra::yew
