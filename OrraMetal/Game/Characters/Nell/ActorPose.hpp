#pragma once
#include "Game/Enemies/Procession.hpp"
#include "Game/Enemies/GalleryRig.hpp"
#include "Game/Enemies/FerryRig.hpp"
#include "Game/Enemies/Widow.hpp"
#include "Game/Characters/Nell/Tissue.hpp"
#include "Game/Characters/Nell/LoadSkin.h"
#include <optional>

namespace orra {
inline std::array<M4, 4> actorLinks( int action, float phase, const applause::Aim& aim ) {
	if ( action == 4 )
		return mournerPose( 4, 0 );
	if ( action == 21 ) {
		const bool second = phase > 1.f;
		return applause::pose( phase - float( second ), second, aim );
	}
	return action == WidowAction ? widowPose( phase ) : Procession::pose( action, phase );
}
// All projections share the same current deformation. Only camera draws
// consume history, and always from the previously submitted render.
inline void bindActor( Joints& j, const Actor& actor, float elapsed, bool camera, float prior, float priorAge,
					   const applause::Aim& previous, const BodyLoad& previousLoad ) {
	const int action = actor.action;
	const auto local = actorLinks( action, actor.phase, actor.aim );
	std::copy( local.begin(), local.end(), j.now );
	j.load = actor.load;
	j.info = { 4, float( action ), actor.phase, 0 };
	j.response = actorResponse( action, actor.phase );
	j.tissue = tissueDrive( action, actor.phase, elapsed );
	if ( camera ) {
		const auto old = actorLinks( action, prior, previous );
		std::copy( old.begin(), old.end(), j.prev );
		j.priorLoad = previousLoad;
		j.priorResponse = actorResponse( action, prior );
		j.priorTissue = tissueDrive( action, prior, priorAge );
	}
}
// One declaration supplies both the live pose palette and the shader
// specialization. A departing actor keeps its own rig until its last draw.
// Other meshes use the unarticulated or four-link path.
struct RigProgram {
	int action;
	struct Input {
		const applause::Aim& aim;
		BodyLoad load;
		float phase, age;
	};
	Fingers ( *pose )( const Input& );
};
inline constexpr RigProgram articulatedRigs[] = {
	{ 4, []( const RigProgram::Input& r ) { return ashJoints( r.load, r.phase, r.age ); } },
	{ 3, []( const RigProgram::Input& r ) { return vow::joints( r.load, r.phase, r.age ); } },
	{ 2, []( const RigProgram::Input& r ) { return pillar::joints( r.load, r.phase ); } },
	{ 12, []( const RigProgram::Input& r ) { return kiln::joints( r.load, r.phase ); } },
	{ 30, []( const RigProgram::Input& r ) { return ferryJoints( r.load, r.phase ); } },
	{ 31, []( const RigProgram::Input& r ) { return rook::joints( r.load, r.phase ); } },
	{ 22, []( const RigProgram::Input& r ) { return courtJoints( r.load, r.phase, r.age ); } },
	{ 23, []( const RigProgram::Input& r ) { return galleryJoints( r.load, r.phase ); } },
	{ 21, []( const RigProgram::Input& r ) { return applause::articulate( r.aim ); } },
};
inline constexpr int rigProgram( int action ) {
	for ( size_t i = 0; i < std::size( articulatedRigs ); ++i )
		if ( articulatedRigs[i].action == action )
			return int( i );
	return -1;
}
static_assert( [] {
	for ( size_t i = 0; i < std::size( articulatedRigs ); ++i )
		if ( articulatedRigs[i].action < 0 || rigProgram( articulatedRigs[i].action ) != int( i ) )
			return false;
	return true;
}() );
inline std::optional<Fingers> actorBones( int action, const applause::Aim& aim, BodyLoad load, float phase,
										  float age ) {
	const int slot = rigProgram( action );
	if ( slot < 0 )
		return std::nullopt;
	return articulatedRigs[slot].pose( { aim, load, phase, age } );
}
inline std::optional<FingerHistory> bindFingers( const Actor& actor, const applause::Aim& prior,
												 const Joints& j, float previousPhase, bool camera ) {
	auto now = actorBones( actor.action, actor.aim, j.load, actor.phase, j.tissue.w );
	if ( !now )
		return std::nullopt;
	return FingerHistory{
		*now, camera ? actorBones( actor.action, prior, j.priorLoad, previousPhase, j.priorTissue.w ).value()
					 : *now };
}
// The selected spectator and one departing spectator can overlap.
// Keep both sets of hair and broken silver through every projection,
// and replace the submitted states only after the camera pass.
struct GallerySubmission {
	struct Active {
		uint32_t id = 0;
		GalleryLocks locks{};
	};
	std::array<Active, 2> stored{}, next{};
	GalleryHistory bind( const Procession& game, const Actor& a, const FingerHistory& fingers, bool camera,
						 bool continuous ) {
		GalleryHistory out{};
		const auto* live = game.locks( a.instance );
		out.now = live ? *live : galleryRest( fingers.now );
		if ( !camera || !continuous )
			out.previous = out.now;
		else {
			const auto it = std::find_if( stored.begin(), stored.end(),
										  [&]( const auto& old ) { return old.id == a.instance; } );
			out.previous = it != stored.end() ? it->locks : galleryRest( fingers.previous );
		}
		if ( camera && live ) {
			const auto it = std::find_if( next.begin(), next.end(), [&]( const auto& entry ) {
				return !entry.id || entry.id == a.instance;
			} );
			if ( it == next.end() )
				throw std::logic_error( "Balcony submission capacity" );
			*it = { a.instance, *live };
		}
		return out;
	}
	void commit() {
		stored = next;
		next = {};
	}
};
} // namespace orra
