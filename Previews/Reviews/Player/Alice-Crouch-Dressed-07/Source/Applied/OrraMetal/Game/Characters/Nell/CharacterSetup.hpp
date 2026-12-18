#pragma once
#include "Game/Runtime/ProjectConfig.hpp"
#include "Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp"
#include "Engine/Rigging/Frontier/FacialRigSystem.hpp"
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp"
#include "Game/Combat/ContactMotionSettings.hpp"
#include "Game/Combat/RecoilConfig.hpp"
#include "Game/Characters/Garments/DressBinding.hpp"
#include "Game/Characters/Garments/Pendants.hpp"
#include "Game/Characters/Locomotion/Traversal.hpp"
#include "Game/Characters/Locomotion/JumpPhrase.hpp"
#include "Game/Characters/Nell/NellContact.h"
#include "Game/Characters/Nell/FootBinding.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Nell/StrandMotion.hpp"

namespace orra {
// Value snapshot taken before the first rest pose. A restart or a copy
// for audio rehearsal must not acquire a newer garment or movement profile.
struct CharacterSetup {
    using Body = ::game::orra::characters::nell::RigConfig;
    using Guide = ::game::orra::characters::nell::StrandMotionConfig;
    using Film = ::game::orra::characters::nell::SkinFilmConfig;
    using Flight = ::game::orra::characters::locomotion::JumpPhraseConfig;
    using Evasion = ::game::orra::characters::locomotion::EvasionPoseConfig;
    using Fittings = ::game::orra::characters::locomotion::GearPoseConfig;
    using Traversal = ::game::orra::characters::locomotion::TraversalConfig;
    using Ground = ::game::orra::characters::locomotion::GroundCarriageConfig;
    using Brace = ::game::orra::characters::locomotion::BraceConfig;
    using Facial = ::engine::rigging::frontier::FacialRigSystemConfig;
    using Ears = ::game::orra::characters::garments::PendantsConfig;
    using Registry = ::engine::core::ConfigRegistry;
    using Anatomy = ::engine::rigging::frontier::AnatomicalSkeletonRigConfig;
    using Recoil = ::game::orra::combat::RecoilConfig;
    Body body;
    Anatomy anatomy;
    Recoil recoil;
    Traversal traversal;
    Flight flight;
    Evasion evasion;
    Fittings fittings;
    Ground ground;
    Ears ears;
    Brace posture;
    using Skin = ::engine::rigging::frontier::GpuSkinningAndMicroDeformConfig;
    Facial face;
    Skin skin;
    combat::ContactMotionSettings contact;
    DressBinding dress;
    Guide guides;
    Film film;
    boot::FootBinding feet = boot::FootBinding::load();

    explicit CharacterSetup( Registry& registry )
        : body( read<Body>( registry, "Characters/Nell/Rig" ) ),
          anatomy( *::engine::core::requireConfigOrThrow( Anatomy::loadDefaultConfig( registry ) ) ),
          recoil( read<Recoil>( registry, "Combat/Recoil" ) ),
          traversal( read<Traversal>( registry, "Characters/Locomotion/Traversal" ) ),
          flight( read<Flight>( registry, "Characters/Locomotion/JumpPhrase" ) ),
          evasion( read<Evasion>( registry, "Characters/Locomotion/EvasionPose" ) ),
          fittings( read<Fittings>( registry, "Characters/Locomotion/GearPose" ) ),
          ground( read<Ground>( registry, "Characters/Locomotion/GroundCarriage" ) ),
          ears( read<Ears>( registry, "Characters/Garments/Pendants" ) ),
          posture( *::engine::core::requireConfigOrThrow( Brace::loadDefaultConfig( registry ) ) ),
          face( *::engine::core::requireConfigOrThrow( Facial::loadDefaultConfig( registry ) ) ),
          skin( *::engine::core::requireConfigOrThrow( Skin::loadDefaultConfig( registry ) ) ),
          contact( combat::ContactMotionSettings::load( registry ) ),
          dress( DressBinding::load( registry ) ),
          guides( read<Guide>( registry, "Characters/Nell/StrandMotion" ) ),
          film( read<Film>( registry, "Characters/Nell/SkinFilm" ) ) {
        // Authoritative clip length and the earring’s measured hinge are
        // registrations. Changing either without its asset is a bad binding.
        if( body.listeningLoopTicks != ListeningTicks )
            throw std::invalid_argument( "Listening cadence disagrees with the fitted eye take" );
        if( body.sprintSpeedCmps > body.dashSpeedCmps || body.dashJumpMinSpeedCmps >= body.dashSpeedCmps )
            throw std::invalid_argument( "Run and dash settings are out of order" );
        if( simd_distance( Pendants::mirror(ears.pinOffsetCm,1.f), nellContactShape().pin ) > .0001f ||
            simd_distance( Pendants::mirror(ears.gemOffsetCm,1.f), nellDropCentre() ) > .0001f )
            throw std::invalid_argument( "Pendant settings disagree with the ear and groom binding" );
    }

    // Standalone solvers have no engine session. Pay for one validated
    // snapshot outside the simulation, including subsequent restarts.
    static const CharacterSetup& standalone(){
        static const CharacterSetup value = []{
            return CharacterSetup( *::game::orra::runtime::projectRegistry() );
        }();
        return value;
    }
private:
    template<class T> static T read( Registry& registry, std::string_view name ){
        return *::engine::core::requireConfigOrThrow( registry.loadGame<T>( name ) );
    }
};
} // namespace orra
