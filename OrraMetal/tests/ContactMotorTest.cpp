#include "Game/Runtime/ProjectConfig.hpp"
#include "Engine/Rigging/Frontier/PoweredAnimationRig.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>
#include <stdexcept>
namespace {
using namespace engine::rigging::frontier;
using namespace engine::physics::ragdoll;
using engine::core::requireConfigOrThrow;
constexpr auto bodyPath="Physics/Ragdoll/ArticulatedRagdoll";
constexpr auto motorPath="Rigging/Frontier/PoweredAnimationRig";
void require(bool good,const char* why){if(!good)throw std::runtime_error(why);}

// A small articulated pendulum provides a measurable effect with no animation.
double hold(const PoweredAnimationRigConfig& config,std::optional<float> local) {
	SkeletonData skeleton;
	skeleton.parentIndex={-1,0};
	skeleton.bindPos={V3{0,0,110},V3{0,0,4}};
	skeleton.bindRot.assign(2,Quat::identity());
	skeleton.bindScale.assign(2,V3{1,1,1});
	skeleton.computeInverseBindPose();
	PoseBuffer target,out;
	target.resize(2);out.resize(2);
	target.setBindPose(skeleton);
	engine::animation::computeModelSpaceFK(skeleton,target);
	using Joint = engine::physics::rigid::frontier::ArticulationJointType;
	std::array<PoweredBoneMotorSpec,2> plan{};
	plan[0].jointType=Joint::Fixed;
	plan[1].boneIndex=1;
	plan[1].parentLinkIndex=0;
	plan[1].jointType=Joint::Revolute;
	plan[1].jointAxisLocal={0.f,1.f,0.f};
	plan[1].comOffsetLocalCm={11.f,0.f,0.f};
	plan[1].gravityCompWeight=local;
	PoweredAnimationRig rig(config);
	require(bool(rig.initialize(skeleton,plan)),"Initialization failed");
	for(int t=0;t<12;++t)require(rig.step(skeleton,target,1.f/120,out).allFinite,"Bad motor");
	auto angles=rig.coordinates();
	require(angles.size()==1 && std::isfinite(angles.front()),"Unexpected solver coordinates");
	const double result=angles.front();
	rig.applyStrikeImpulse(1,V3{0,0,-1},V3{11,0,0});
	const auto velocity=rig.velocities()[0];
	require(velocity!=0,"Missing dynamics");
	rig.triggerKnockdown(.11f);
	require(velocity==rig.velocities()[0] && rig.globalEffortScale()==.11f,"Release lost momentum");
	require(!rig.initialize(skeleton,std::span<const PoweredBoneMotorSpec>{})&&!rig.isInitialized()&&
			rig.coordinates().empty()&&rig.velocities().empty(),"Stale link state after failed bind");
	return result;
}
void active() {
	auto registry=game::orra::runtime::projectRegistry();
	auto set=[&](const char* patch) {
		registry->setEngineOverrideJson(motorPath,patch);
		return *requireConfigOrThrow(PoweredAnimationRigConfig::loadDefaultConfig(*registry));
	};
	const auto free=set(R"({"default_gravity_comp_weight":0.0})");
	const auto full=set(R"({"default_gravity_comp_weight":1.0})");
	const double a=hold(free,{}), b=hold(full,{}), c=hold(free,1), e=hold(full,0);
	std::printf("Gravity response %.9g %.9g locally reversed %.9g %.9g\n",a,b,c,e);
	require(a==e&&b==c&&std::abs(a)>std::abs(b),"Motor ignored config or explicit zero");
}
void recoil() {
	auto registry=game::orra::runtime::projectRegistry();
	registry->setEngineOverrideJson(bodyPath,R"({"motor_decay_rate":3.2,"recovery_duration_s":0.37,
		 "recoil_parent_propagation_decay":0.0,"recoil_max_pos_cm":0.5,"recoil_max_rot_rad":0.09,
		 "recoil_pos_stiffness":165.0})");
	const auto config=*requireConfigOrThrow(registry->loadEngine<ArticulatedRagdollConfig>(bodyPath));
	std::array<BoneDef,3> defs{};
	std::array<engine::physics::collision::Transform,3> rest{};
	for(int i=0;i<3;++i){defs[i].parentBone=i-1;rest[i].posCm={0,0,float(54+i*19)};}
	engine::physics::rigid::ParallelPhysicsWorld world;
	ArticulatedRig dynamic, additive;
	dynamic.build(world,defs,rest,config);
	additive.initializeRecoil(defs,rest,config);
	for(auto* s:{&dynamic,&additive}){
		const auto r=s->applyHitImpulse(2,V3{0,60,0},rest[2].posCm+V3{0,0,6});
		s->stepAdditiveRecoil(1.f/120.f);
		const auto& recoil=s->bones.back().recoil;
		const float d=simd_length(recoil.posOffsetCm),a=simd_length(recoil.rotOffsetRad);
		std::printf("%d receivers motion %.6g cm %.6g rad\n",int(r.affectedBones),d,a);
		require(r.affectedBones==1&&std::abs(d-.5f)<1.e-5f&&std::abs(a-.09f)<1.e-5f&&
			recoil.posStiffness==165.f&&s->motorDecayRate==3.2f,"Recoil lost configured bounds");
	}
	dynamic.triggerKnockdown(world,1,V3{});
	require(dynamic.motorDecayRate==config.motorDecayRate,"Lost inherited decay");
	dynamic.beginRecovery(world);
	require(dynamic.recoveryDurationS==config.recoveryDurationS,"Lost inherited duration");
	dynamic.triggerKnockdown(world,1,V3{},.8f,0.f);
	require(!dynamic.motorDecayRate,"Explicit zero was replaced");
	dynamic.beginRecovery(world,.83f);
	require(dynamic.recoveryDurationS==.83f,"Explicit recovery ignored");
}
}
int main() {
	try {active();recoil();}
	catch(const std::exception& e){std::fprintf(stderr,"ContactMotorTest %s\n",e.what());return 1;}
}
