#pragma once

// Figures: a body built by the engine's AutoRigBuilder, posed by its FullBodyIKSolver, keyed on its
// ModelingTrack and checked by its motion audit. A figure is for blocking somebody the engine animates.
// Nell is not built this way and is never shown through this: her body is the game's own.

#include "Engine/Rigging/Frontier/AutoRigBuilder.hpp"
#include "Engine/Rigging/FullBodyIK.hpp"
#include "Engine/Tools/AnimationModelingGraph.hpp"
#include "Show.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace orra::stage {

namespace rigging = ::engine::rigging;
namespace modeling = ::engine::tools::modeling;
namespace animation = ::engine::animation;

// The bodies the engine can make by itself. Each is one function of the builder's, so the list is here.
enum class FigureRecipe : uint8_t { Biped, WingedQuadrupedBoss };

struct FigureBody {
	FigureRecipe recipe = FigureRecipe::Biped;
	simd_float3 standsCm{ 0.f, 0.f, 0.f };
	float yawRad = 0.f;
};

// One pose at one moment: where the engine's solver is asked to put which bones.
struct FigureKey {
	float seconds = 0.f;
	modeling::PosePhaseLabel phase = modeling::PosePhaseLabel::Transfer;
	modeling::TcbParams tcb{};
	bool leftFootContact = false;
	bool rightFootContact = false;
	bool leftHandContact = false;
	bool rightHandContact = false;
	// Lets the hips rise or sink to a height above the ground.
	bool setPelvisHeight = false;
	float pelvisHeightCm = 94.f;
	// Keeps the weight over the feet that are down.
	bool balance = false;
};

[[nodiscard]] inline rigging::frontier::RigDnaRecipe recipeOf( FigureRecipe which ) {
	return which == FigureRecipe::WingedQuadrupedBoss ? rigging::frontier::AutoRigBuilder::makeWingedQuadrupedBossDnaRecipe()
													 : rigging::frontier::AutoRigBuilder::makeBipedDnaRecipe();
}

class Figures final : public System {
public:
	static void describe( std::vector<Kind>& kinds, const rigging::frontier::AutoRigBuilderConfig& config ) {
		// Every bone any of the engine's bodies has, by the builder's own name for it.
		std::vector<std::string> bones;
		std::set<std::string> seen;
		const rigging::frontier::AutoRigBuilder builder( config );
		for ( const auto& [number, name] : describe::choices<FigureRecipe>().names ) {
			const auto built = builder.build( recipeOf( FigureRecipe( number ) ) );
			if ( !built )
				continue;
			for ( const std::string& bone : built.value().boneNames )
				if ( seen.insert( bone ).second )
					bones.push_back( bone );
		}
		std::vector<std::string> roots = bones;
		roots.insert( roots.begin(), std::string() );

		kinds.push_back( Kind::of<FigureBody>( "figure", "body" )
							 .place( "standsCm" )
							 .aim( "yawRad" )
							 .looks( "body", "third" )
							 .first( { "recipe", "yawRad" } ) );
		Kind goal = Kind::of<rigging::IkEffector>( "figure", "goal" );
		goal.own( "boneIndex" )
			.own( "chainRootBone" )
			.choose( "bone", bones )
			.choose( "chainRoot", roots )
			.place( "targetPos" )
			.place( "poleTargetPos" )
			.when( "poleTargetPos", "usePoleTarget", { "true" } )
			.when( "targetRot", "kind", { "PositionAndRotation" } )
			.when( "rotWeight", "kind", { "PositionAndRotation", "LookAt" } )
			.when( "lookAxisLocal", "kind", { "LookAt" } );
		kinds.push_back( Kind::of<FigureKey>( "figure", "pose" )
							 .link( "figure", { "figure.body" } )
							 .time( "seconds" )
							 .list( "goals", goal.rules, 64 )
							 .fresh( "goals", Json::object().set( "active", true ) )
							 .when( "pelvisHeightCm", "setPelvisHeight", { "true" } )
							 .level( "pelvisHeightCm", { .from = "figure" } )
							 .looks( "pose", "third" )
							 .first( { "figure", "seconds", "goals", "phase" } ) );
		if ( kinds.back().fault.empty() )
			kinds.back().fault = goal.fault;
	}

	void build( Setting& setting, Recorder& record ) override {
		using namespace rigging;
		const auto rigged = configured<frontier::AutoRigBuilderConfig>( setting, "Rigging/Frontier/AutoRigBuilder" );
		const auto solving = configured<FullBodyIKConfig>( setting, "Rigging/FullBodyIK" );
		const auto keyed = configured<modeling::AnimationModelingGraphConfig>( setting, "Tools/AnimationModelingGraph" );
		const frontier::AutoRigBuilder builder( rigged );
		const FullBodyIKSolver solver( solving );
		Faults& faults = setting.faults;
		const double rate = std::min( setting.document.rate, 7200. / setting.document.seconds );
		const uint32_t frames = uint32_t( setting.document.seconds * rate ) + 1u;

		for ( const Item& item : setting.document.items ) {
			if ( item.kind != "figure.body" )
				continue;
			const auto made = stage::made<FigureBody>( item, faults );
			if ( !made )
				continue;
			auto built = builder.build( recipeOf( made->recipe ) );
			if ( !built ) {
				faults.push_back( { item.id, "recipe", "the engine could not build this body" } );
				continue;
			}
			Body body;
			body.id = item.id;
			body.asset = std::move( built ).value();
			body.stands = made->standsCm;
			body.yaw = made->yawRad;
			const SkeletonData& skeleton = body.asset.skeleton;
			const uint32_t bones = skeleton.boneCount();

			// Every bone's limits before the first solve: the solver gives a bone it knows nothing about a
			// loose ball joint and then holds every bone to what it has.
			FullBodyIKWorkspace workspace;
			workspace.prepare( skeleton, solving );
			for ( const JointConstraint& limit : body.asset.constraints )
				workspace.setConstraint( limit );

			modeling::ModelingTrack track( item.id, bones, keyed );
			std::vector<const Item*> keys;
			for ( const Item& each : setting.document.items )
				if ( each.kind == "figure.pose" && each.values.at( "figure" ).string() == item.id )
					keys.push_back( &each );
			std::stable_sort( keys.begin(), keys.end(), []( const Item* a, const Item* b ) {
				return a->values.at( "seconds" ).number() < b->values.at( "seconds" ).number();
			} );
			uint32_t taken = 0;
			for ( const Item* each : keys ) {
				const auto key = stage::made<FigureKey>( *each, faults, {}, { "figure", "goals" } );
				if ( !key )
					continue;
				// Each pose is solved from the body as it was built, so the same goals give the same pose
				// whatever came before.
				animation::PoseBuffer pose;
				pose.resize( bones );
				pose.setBindPose( skeleton );
				FullBodyIKRequest request;
				request.configure( solving );
				request.pelvisBoneIndex = uint32_t( std::max( body.asset.pelvisBone, 0 ) );
				request.enablePelvisHeightAdjust = key->setPelvisHeight;
				request.desiredPelvisHeightCm = key->pelvisHeightCm;
				request.enableComBalance = key->balance;
				describe::Problems problems;
				Shape marks{ "dots", "quiet", {} };
				uint32_t at = 0;
				for ( const Json& given : each->values.at( "goals" ).items() ) {
					const std::string where = "goals[" + std::to_string( at++ ) + "]";
					IkEffector goal{};
					Json plain = Json::object();
					for ( const auto& [name, value] : given.members() )
						if ( name != "bone" && name != "chainRoot" )
							plain.set( name, value );
					describe::write( goal, plain, problems, where );
					const std::string_view bone = given.at( "bone" ).string();
					const int32_t index = body.asset.findBone( bone.empty() && !body.asset.boneNames.empty() ? body.asset.boneNames.front() : bone );
					if ( index < 0 ) {
						problems.push_back( { where + ".bone", "is not a bone of this body" } );
						continue;
					}
					goal.boneIndex = uint32_t( index );
					if ( const std::string_view root = given.at( "chainRoot" ).string(); !root.empty() ) {
						goal.chainRootBone = body.asset.findBone( root );
						if ( goal.chainRootBone < 0 )
							problems.push_back( { where + ".chainRoot", "is not a bone of this body" } );
					}
					// A goal is laid down on the stage and given to the solver where the body would see it.
					marks.points.push_back( v3( goal.targetPos ) );
					goal.targetPos = body.seen( goal.targetPos );
					goal.poleTargetPos = body.seen( goal.poleTargetPos );
					if ( !request.addEffector( goal ) )
						problems.push_back( { where, "is one goal more than the solver takes" } );
				}
				for ( const describe::Problem& problem : problems )
					faults.push_back( { each->id, problem.path, problem.message } );
				if ( !problems.empty() )
					continue;
				const auto solved = solver.solve( skeleton, request, pose, workspace );
				if ( !solved ) {
					faults.push_back( { each->id, "goals", "the engine's solver would not solve this pose" } );
					continue;
				}
				if ( !marks.points.empty() )
					record.shape( each->id, std::move( marks ) );
				record.value( each->id, "missCm", solved.value().maxPositionErrorCm );
				record.value( each->id, "strain", solved.value().maxJointViolationRatio );
				// A goal the body cannot reach is said, with how far short it falls.
				if ( solved.value().maxPositionErrorCm > std::max( 1.f, solving.positionToleranceCm * 20.f ) ) {
					char text[96];
					std::snprintf( text, sizeof text, "cannot be reached: %.0f cm short", double( solved.value().maxPositionErrorCm ) );
					faults.push_back( { each->id, "goals", text } );
				}

				modeling::ModelingKeyframe frame;
				frame.timeSec = std::max( key->seconds, 0.f );
				frame.frameNumber = uint32_t( std::lround( frame.timeSec * rate ) );
				frame.phase = key->phase;
				frame.label = each->name.empty() ? each->id : each->name;
				frame.isBreakdown = true;
				frame.tcb = key->tcb;
				frame.leftFootContact = key->leftFootContact;
				frame.rightFootContact = key->rightFootContact;
				frame.leftHandContact = key->leftHandContact;
				frame.rightHandContact = key->rightHandContact;
				for ( uint32_t bone = 0; bone < bones; ++bone ) {
					frame.localPos.push_back( simd_float3{ pose.posX[bone], pose.posY[bone], pose.posZ[bone] } );
					frame.localRot.push_back( { pose.rotX[bone], pose.rotY[bone], pose.rotZ[bone], pose.rotW[bone] } );
					frame.localScale.push_back( simd_float3{ pose.scaleX[bone], pose.scaleY[bone], pose.scaleZ[bone] } );
				}
				if ( !track.addKeyframe( std::move( frame ) ) )
					faults.push_back( { each->id, "seconds", "the engine's track would not take this pose" } );
				else
					++taken;
			}

			// The whole shot, a pose for every frame: for the picture, and for the engine's audit of the motion.
			modeling::SampledMotionClip clip;
			clip.title = item.id;
			clip.boneCount = bones;
			clip.sampleRateHz = float( rate );
			animation::PoseBuffer pose;
			pose.resize( bones );
			body.places.assign( size_t( frames ) * bones, V3{} );
			for ( uint32_t index = 0; index < frames; ++index ) {
				bool left = false, right = false;
				pose.setBindPose( skeleton );
				if ( !taken || !track.evaluateAtTime( skeleton, float( index / rate ), pose, {}, &left, &right ) )
					animation::computeModelSpaceFK( skeleton, pose );
				modeling::SampledMotionFrame sample;
				sample.frameIndex = index;
				sample.timeSec = float( index / rate );
				sample.hasExplicitContacts = taken > 0;
				sample.leftFootContact = left;
				sample.rightFootContact = right;
				for ( uint32_t bone = 0; bone < bones; ++bone ) {
					sample.localPos.push_back( simd_float3{ pose.posX[bone], pose.posY[bone], pose.posZ[bone] } );
					sample.localRot.push_back( { pose.rotX[bone], pose.rotY[bone], pose.rotZ[bone], pose.rotW[bone] } );
					sample.localScale.push_back( simd_float3{ pose.scaleX[bone], pose.scaleY[bone], pose.scaleZ[bone] } );
					sample.modelPos.push_back( simd_float3{ pose.modelPosX[bone], pose.modelPosY[bone], pose.modelPosZ[bone] } );
					sample.modelRot.push_back(
						{ pose.modelRotX[bone], pose.modelRotY[bone], pose.modelRotZ[bone], pose.modelRotW[bone] } );
					body.places[size_t( index ) * bones + bone] =
						body.shown( { pose.modelPosX[bone], pose.modelPosY[bone], pose.modelPosZ[bone] } );
				}
				sample.centerOfMassCm = sample.modelPos[size_t( request_root( body ) )];
				clip.frames.push_back( std::move( sample ) );
			}
			if ( taken >= 2u )
				audit( body, clip, keyed, rate, faults );

			// Which bone hangs from which, said once: the picture joins them frame by frame.
			std::string joined;
			for ( uint32_t bone = 0; bone < bones; ++bone ) {
				if ( skeleton.parentIndex[bone] < 0 )
					continue;
				joined += body.asset.boneNames[bone] + ">" + body.asset.boneNames[size_t( skeleton.parentIndex[bone] )] + ",";
			}
			record.text( item.id, "bones", joined );
			record.value( item.id, "boneCount", bones );
			record.value( item.id, "yawRad", body.yaw );
			bodies_.push_back( std::move( body ) );
		}
		// A pose that names no body on the stage is said, and plays no part.
		for ( const Item& item : setting.document.items ) {
			if ( item.kind != "figure.pose" )
				continue;
			const std::string_view named = item.values.at( "figure" ).string();
			if ( std::none_of( bodies_.begin(), bodies_.end(), [&]( const Body& body ) { return body.id == named; } ) )
				faults.push_back( { item.id, "figure", named.empty() ? "poses nobody yet" : "poses a body that is not on the stage" } );
		}
	}

	void step( Frame& frame, Recorder& record ) override {
		for ( const Body& body : bodies_ ) {
			const uint32_t bones = body.asset.skeleton.boneCount();
			if ( size_t( frame.index + 1u ) * bones > body.places.size() )
				continue;
			const V3* now = body.places.data() + size_t( frame.index ) * bones;
			for ( uint32_t bone = 0; bone < bones; ++bone )
				record.place( body.id, "j." + body.asset.boneNames[bone], now[bone] );
			record.place( body.id, "positionCm", v3( body.stands ) );
			// Where it is, for a camera or a light that follows it: its hips.
			frame.places[body.id] = now[size_t( request_root( body ) )];
		}
	}

private:
	struct Body {
		std::string id;
		rigging::frontier::BuiltRigAsset asset;
		simd_float3 stands{ 0.f, 0.f, 0.f };
		float yaw = 0.f;
		// Where every bone is in every frame, on the stage.
		std::vector<V3> places;

		// A place on the stage as the body sees it, and a place of the body's as the stage sees it. The body
		// stands at a place and is turned about the upright.
		[[nodiscard]] simd_float3 seen( simd_float3 world ) const noexcept {
			const simd_float3 d = world - stands;
			const float c = std::cos( -yaw ), s = std::sin( -yaw );
			return { d.x * c - d.y * s, d.x * s + d.y * c, d.z };
		}
		[[nodiscard]] V3 shown( simd_float3 model ) const noexcept {
			const float c = std::cos( yaw ), s = std::sin( yaw );
			return { double( stands.x ) + model.x * c - model.y * s, double( stands.y ) + model.x * s + model.y * c,
					 double( stands.z ) + model.z };
		}
	};

	[[nodiscard]] static uint32_t request_root( const Body& body ) noexcept {
		return uint32_t( std::max( body.asset.pelvisBone, 0 ) );
	}

	// The engine's own check of the motion. Each kind of defect is said once, with how often and when first.
	static void audit( const Body& body, const modeling::SampledMotionClip& clip,
					   const modeling::AnimationModelingGraphConfig& config, double rate, Faults& faults ) {
		modeling::AuditRigSpec spec;
		spec.rootBone = std::max( body.asset.pelvisBone, 0 );
		spec.spineBones = body.asset.spineBones;
		for ( const auto& leg : body.asset.legs ) {
			const int32_t foot = leg.ankle >= 0 ? leg.ankle : leg.ball;
			if ( foot < 0 )
				continue;
			if ( spec.leftFootBone < 0 && leg.sideSign > 0.f )
				spec.leftFootBone = foot;
			else if ( spec.rightFootBone < 0 && leg.sideSign < 0.f )
				spec.rightFootBone = foot;
			else
				spec.extraFootBones.push_back( uint32_t( foot ) );
		}
		const modeling::MotionAuditReport report = modeling::auditMotionClip( body.asset.skeleton, clip, spec, config );
		std::map<uint8_t, std::pair<uint32_t, const modeling::MotionDefect*>> first;
		for ( const modeling::MotionDefect& defect : report.defects ) {
			auto& [count, kept] = first[uint8_t( defect.kind )];
			if ( !count++ )
				kept = &defect;
		}
		for ( const auto& [kind, found] : first ) {
			char when[64];
			std::snprintf( when, sizeof when, " (%u frames, first at %.2f s)", found.first, found.second->frameIndex / rate );
			faults.push_back( { body.id, "", std::string( found.second->message() ) + when } );
		}
	}

	std::vector<Body> bodies_;
};

} // namespace orra::stage
