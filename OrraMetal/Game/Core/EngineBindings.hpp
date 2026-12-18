#pragma once
#ifndef __METAL_VERSION__

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Deadlines.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/FlatMap.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Graph/Blend.hpp"
#include "Engine/Graph/Program.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Engine/Physics/Collision/RigidGeometry.hpp"
#include "Engine/Physics/Collision/StaticQBVH4.hpp"
#include "Engine/Physics/Rigid/CollisionFilter.hpp"
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Engine/Physics/Rigid/Types.hpp"
#include "Engine/Physics/Thermo/Condensation.hpp"
#include "Engine/Physics/Thermo/Enthalpy.hpp"
#include "Engine/Physics/Thermo/LiquidCondition.hpp"
#include "Engine/Physics/Thermo/LiquidProperties.hpp"
#include "Engine/Physics/Thermo/WaterEquation.hpp"
#include "Engine/Physics/Thermo/WaveModes.hpp"
#include "Resources/Generated/LiquidFill.hpp"
#include "Resources/Generated/LiquidMaterial.hpp"

// ============================================================================
// Saint Orra Game-Layer Engine Bindings
//
// Strictly owned by Game/ (Engine/ NEVER includes Game/). Imports reusable
// `engine::*` subsystems into Saint Orra's structured `game::orra::*`
// namespaces and provides the narrow compatibility bindings required by the
// immutable collaborator hands-off files (Lighting/FrontGlass.hpp,
// Resources/Generated/CoverGlass.hpp, Environment/Coursing.h) and generated
// Saint Orra graphs/resources.
// ============================================================================

namespace engine {
namespace events {}
namespace tick {}
} // namespace engine

namespace game::orra {

namespace core = ::engine::core;
namespace ecs = ::engine::ecs;
namespace fx = ::engine::fx;
namespace jobs = ::engine::jobs;
namespace graph = ::engine::graph;
namespace events = ::engine::events;
namespace tick = ::engine::tick;
namespace physics_engine = ::engine::physics;

using ::engine::core::ConfigError;
using ::engine::core::ConfigErrorCode;
using ::engine::core::ConfigException;
using ::engine::core::ConfigObject;
using ::engine::core::ConfigReader;
using ::engine::core::ConfigRegistry;
using ::engine::core::ConfigResult;
using ::engine::core::FlatHashMap;
using ::engine::core::FlatHashSet;
using ::engine::core::FlatMap;
using ::engine::core::M4;
using ::engine::core::Mesh;
using ::engine::core::SimulationHz;
using ::engine::core::SimulationTick;
using ::engine::core::V2;
using ::engine::core::V3;
using ::engine::core::V4;
using ::engine::core::Vertex;

using ::engine::ecs::Components;
using ::engine::ecs::ComponentTraits;
using ::engine::ecs::Context;
using ::engine::ecs::Delivery;
using ::engine::ecs::Entity;
using ::engine::ecs::Messages;
using ::engine::ecs::Registry;
using ::engine::ecs::TraitsList;

namespace characters {
namespace nell {}
namespace groom {}
namespace garments {}
namespace locomotion {}
} // namespace characters
namespace enemies {}
namespace wildlife {}
namespace city {}
namespace environment {}
namespace combat {}
namespace audio {}
namespace ai {}
namespace runtime {}

} // namespace game::orra

// Narrow game-layer compatibility bridge for existing Saint Orra translation
// units, generated Resources/Graphs headers, and immutable hands-off files.
namespace orra {

using namespace ::engine::core;
using namespace ::engine::ecs;
namespace core = ::engine::core;
namespace fx = ::engine::fx;
namespace jobs = ::engine::jobs;
namespace graph {
using namespace ::engine::graph;
} // namespace graph

namespace physics {
using namespace ::engine::physics::rigid;
using namespace ::engine::physics::collision;
namespace rigid {
using namespace ::engine::physics::rigid;
using namespace ::engine::physics::collision;
} // namespace rigid
namespace ordinary {
using namespace ::engine::physics::thermo::ordinary;
} // namespace ordinary
namespace water {
using ::engine::physics::thermo::Dispersion;
namespace modes {
using namespace ::engine::physics::thermo::modes;
} // namespace modes
} // namespace water
namespace liquids {
using namespace ::engine::physics::thermo;
using ::engine::physics::thermo::advance;
using ::engine::physics::thermo::atPhase;
using ::engine::physics::thermo::charge;
using ::engine::physics::thermo::Condition;
using ::engine::physics::thermo::Data;
using ::engine::physics::thermo::evaluate;
using ::engine::physics::thermo::evaporate;
using ::engine::physics::thermo::Fill;
using ::engine::physics::thermo::FillData;
using ::engine::physics::thermo::Placement;
using ::engine::physics::thermo::Profile;
inline const Profile* fromAsset( const ::orra::Resource<::orra::resources::LiquidMaterial::Data>* r ) {
	return r ? ::engine::physics::thermo::catalog::find( r->uuid ) : nullptr;
}
inline const Profile& fromAsset( const ::orra::Resource<::orra::resources::LiquidMaterial::Data>& r ) {
	const auto* p = ::engine::physics::thermo::catalog::find( r.uuid );
	if ( !p )
		throw std::invalid_argument( "Unregistered liquid" );
	return *p;
}
inline Properties evaluate( const ::orra::Resource<::orra::resources::LiquidMaterial::Data>& r, double k,
							double p = ::engine::physics::thermo::atmospherePa ) {
	return ::engine::physics::thermo::evaluate( fromAsset( r ), k, p );
}
inline Charge charge( const ::orra::Resource<::orra::resources::LiquidMaterial::Data>& r, double k, double p,
					  double m ) {
	return ::engine::physics::thermo::charge( fromAsset( r ), k, p, m );
}
inline Exchange advance( const ::orra::Resource<::orra::resources::LiquidMaterial::Data>& r, double p, Charge c,
						 double q = 0. ) {
	return ::engine::physics::thermo::advance( fromAsset( r ), p, c, q );
}
inline Exchange evaporate( const ::orra::Resource<::orra::resources::LiquidMaterial::Data>& r, double p,
						   Charge c, double kg, double q = 0. ) {
	return ::engine::physics::thermo::evaporate( fromAsset( r ), p, c, kg, q );
}
inline Properties atPhase( const ::orra::Resource<::orra::resources::LiquidMaterial::Data>& r, double p,
						   const Phase& ph ) {
	return ::engine::physics::thermo::atPhase( fromAsset( r ), p, ph );
}
namespace enthalpy {
using namespace ::engine::physics::thermo::enthalpy;
} // namespace enthalpy
namespace modes {
using namespace ::engine::physics::thermo::modes;
} // namespace modes
} // namespace liquids
namespace field {
namespace moist {
using namespace ::engine::physics::thermo::moist;
} // namespace moist
} // namespace field
} // namespace physics

} // namespace orra

#endif // !__METAL_VERSION__
