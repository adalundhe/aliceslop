#define FVector CarbonFormattingVector
#include "tests/SurfaceProbe.hpp"
#undef FVector
#include <filesystem>
#include "tests/FootSupport.hpp"
#include "Resources/Generated/SkeletonBind.hpp"
#include "Game/Runtime/Observe.hpp"
#include "Game/Characters/Nell/SkeletonBind.hpp"
#include "Game/Combat/Combat.hpp"
#include "Game/Combat/ReceivingSkin.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Nell/Groom.hpp"
#include "Game/Characters/Garments/DressMotion.hpp"
#include "Game/City/Tape.hpp"
#include "Game/Combat/ParryRoute.hpp"
#include "Game/Characters/Nell/PlayerRoute.hpp"
#include "Game/Characters/Garments/Sole.hpp"
#include "Game/Runtime/Residency.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <vector>
#include "Outline.hpp"
using namespace orra;


namespace {
void require( bool ok, const char* message, int i = -1 ) {
	if ( !ok )
		throw std::runtime_error( std::string( message ) + " at tick " + std::to_string( i ) );
}
struct InputSink {
	bool portrait = false;
	float yaw = 0, pitch = 0, zoom = 1;
	void setPortrait( bool value ) { portrait = value; }
	void reviewMark( uint16_t ) { throw std::logic_error( "F moved the actor" ); }
	void answer() { throw std::logic_error( "F supplied E" ); }
};
namespace fs = std::filesystem;
using Point=std::array<float,3>;
Point coords(V3 p) {return {p.x,p.y,p.z};}
struct Position {
    std::array<float,24> facts;
    Point centre[27];
    Point pad[2][std::size(boot::tread)];
};
struct TrialScene {
    const fs::path output;
    const Rig& resting;
    const combat::ReceivingSkin& receiving;
    profileStudy::Outline& shape;
    void run(const std::string& route) const {
        Rig r = resting;
        PlayerRoute plan(route);
        const auto mark=plan.plan.mark;
        if(PlayerStart::fixed(mark)){
            auto start=PlayerStart::station(mark);
            r.position=start.cm;
            r.yaw=start.yaw;
        }else if(mark==StartMark::ClearLane)r.position.x=-765.f;
        else require(mark==StartMark::Street,"Unsupported start");
        const float heading=r.yaw;
        Registry world;
        Residency residents;
        Entity player, camera;
        residents.initialize(world,player,camera);
        City city;
        city.stream(r.position);
        Cast cast;
        Procession game;
        cast.load();
        game.load();
        game.prepareContact(receiving);
        game.review(-1);
        game.step(0,r.position,{},nullptr,nullptr,nullptr,&world);
        cast.step(0,r.position,city);
        residents.publish(world,cast,game);
        game.RegisterContact(cast);
        uint32_t focusId=0;
        Controls controls;
        InputSink sink;
        int steps=2*plan.frames();
        plan.enqueue(controls);
        const auto prefix=(output/route).string();
        auto fresh=[](auto file){
            FILE* out=fopen(file.c_str(),"wbx");
            if(!out)throw std::runtime_error(file);return out;
        };
        FILE* data=fresh(prefix+".body");
        FILE* sight=fresh(prefix+".eyes");
        FILE* pose=fresh(prefix+".palette");
        FILE* log=fresh(prefix+".events");
        FILE* cueLog=fresh(prefix+".perception");
        FILE* stamps=fresh(prefix+".stamps");
        fprintf(cueLog,"i visual attended fixed challenger interest warning loom x y z\n");
        fprintf(log,"# %d %zu %zu\n",steps,sizeof(Position)/sizeof(float),std::size(boot::tread));
        for(auto surf:city.supports()){
            if(simd_length(surf.origin.xy-r.position.xy)>525.f)continue;
            fprintf(log,"@ %d %.4f %.4f %.4f %.5f %.5f %.4f %.4f %.4f %.4f\n",
                int(surf.form),surf.origin.x,surf.origin.y,surf.origin.z,surf.forward.x,surf.forward.y,
                surf.halfWidth,surf.depth,surf.baseZ,surf.rung);
        }
        for(int i=0;i<steps;++i){
            require(controls.due(double(i+1)/120.,i)==uint64_t(i+1),"input time",i);
            const auto cmd=controls.consume(i,sink);
            auto wish=worldWish(heading,cmd.forward,cmd.side);
            if(simd_length_squared(wish)>1.f)wish=simd_normalize(wish);
            if(!cmd.focus) focusId=0;
            auto cue=perceive(r,city,cast,game,focusId);
            if(cmd.focus&&!focusId&&cue.visualTarget()){
                focusId=cue.visualTarget();
                cue=perceive(r,city,cast,game,focusId);
            }
            const bool attending=cue.visualTarget()&&(cue.fixed||cue.challenger||cue.warning>0.f||cue.loom>0.f);
            fprintf(cueLog,"%d %u %d %d %d %.9g %.9g %.9g %.9g %.9g %.9g\n",i,
                unsigned(cue.visualTarget()),int(attending),int(cue.fixed),int(cue.challenger),
                double(cue.interest),double(cue.warning),double(cue.loom),
                double(cue.markCm.x),double(cue.markCm.y),double(cue.markCm.z));
            r.stepTick(wish,cmd.sprint,city,cast,cmd.jump,cmd.dash,cue,cmd.parry,cmd.intent,&world);
            constexpr float dt=1.f/120.f;
            game.step(dt,r.position,receiver(r,r.parryTarget()),nullptr,&city,nullptr,&world);
            cast.step(dt,r.position,city);
            residents.publish(world,cast,game);
            game.RegisterContact(cast);
            const uint64_t evidence[]={r.digest(),
                poseStamp(r.bones,r.muscles,r.skirt,r.hair,r.face,r.neckline,r.hands,r.settings,
                    clothStamp(r.clothField()),r.temple,strandStamp(r.strandFrames()),r.carried)};
            require(fwrite(evidence,sizeof evidence,1,stamps)==1,"control stamps",i);
            @autoreleasepool {
                shape.sample(r,city,unsigned(i));
                const uint64_t seen=poseStamp(r.bones,r.muscles,r.skirt,r.hair,r.face,r.neckline,r.hands,r.settings,
                    clothStamp(r.clothField()),r.temple,strandStamp(r.strandFrames()),r.carried);
                require(seen==evidence[1]&&r.digest()==evidence[0],"Surface study changed committed pose",i);
            }
            for(auto event:r.changes().read())
                fprintf(log,"%d %u %u %u %u\n",i,unsigned(event.kind),unsigned(event.key),event.sides,event.stroke);
            auto xyz=[&](int k,V3 p){
                auto v=simd_mul(r.bones[k],simd_make_float4(p,1.f)).xyz;
                const float c=cosf(r.yaw),s=sinf(r.yaw);
                return coords(r.position+V3{c*v.x-s*v.y,s*v.x+c*v.y,v.z});
            };
            const auto& b=resources::SkeletonBind::Nell.data;
            Position frame{
                {r.position.x,r.position.y,r.position.z,r.yaw,r.speed,r.phase,r.bodyLevelCm(),r.supportZ(),
                cmd.forward,cmd.side,float(cmd.sprint),float(cmd.dash),float(cmd.jump),float(cmd.intent.held),
                float(cmd.intent.pressed),float(r.actions()),float(r.airborne()),float(r.evading()),float(r.dashing()),
                float(r.freeStanding()),float(r.longJump()),float(r.gearStowed()),r.breath,float(r.changingGear())},
                {xyz(0,b.hipCentreCm),xyz(0,b.waistCm),xyz(16,b.lumbarCm),xyz(17,b.ribsCm),
                 xyz(15,b.neckCm),xyz(2,b.headCm),xyz(2,b.headTailCm),xyz(2,b.headTailCm+V3{10,0,0}),
                 xyz(3,b.leftShoulderCm),xyz(4,b.leftElbowCm),xyz(5,b.leftWristCm),xyz(5,b.leftHandTailCm),
                 xyz(9,b.leftHipCm),xyz(10,b.leftKneeCm),xyz(11,b.leftAnkleCm),xyz(11,b.leftBootTailCm),
                 xyz(6,b.rightShoulderCm),xyz(7,b.rightElbowCm),xyz(8,b.rightWristCm),xyz(8,b.rightHandTailCm),
                 xyz(12,b.rightHipCm),xyz(13,b.rightKneeCm),xyz(14,b.rightAnkleCm),xyz(14,b.rightBootTailCm),
                 xyz(1,b.leftClavicleCm),xyz(1,b.rightClavicleCm),coords(r.crownWorldCm())},{}
            };
            for(int side:{0,1}){
                auto points=test::tread(r,side);
                for(size_t index=0;index<points.size();++index)frame.pad[side][index]=coords(points[index]);
            }
            require(fwrite(&frame,sizeof(frame),1,data)==1,"position write",i);
            for(unsigned side=0;side<2;side++){
                const V3 eye=r.eyes.axis[side].xyz;
                const V3 view=simd_mul(r.bones[2],simd_make_float4(eye,0.f)).xyz;
                const float g[]={eye.x,eye.y,eye.z,view.x,view.y,view.z,r.eyes.film[side].z};
                require(fwrite(g,sizeof(g),1,sight)==1,"eye write",i);
            }
            for(unsigned joint=0;joint<18;++joint) require(fwrite(&r.bones[joint],sizeof(M4),1,pose)==1,"pose palette",i);
        }
        require(fclose(cueLog)==0&&fclose(stamps)==0,"cue seal");
        require(fclose(sight)==0&&fclose(data)==0&&fclose(log)==0&&fclose(pose)==0,"position seal");
        printf("%s %d %.3f %.3f %.3f speed %.3f end %u digest %016llx\n",route.c_str(),steps,
            r.position.x,r.position.y,r.position.z,r.speed,r.actions(),(unsigned long long)r.digest());
        fflush(stdout);
    }
};
}
int main(int argc,char** argv){
    if(argc!=3||std::string_view(argv[2])!="crouch-pace")return 2;
    @autoreleasepool {
    try{
        auto shape=std::make_unique<profileStudy::Outline>(argv[1]);
        auto& gpu=shape->gpu;
        Rig ready;
        ready.attachEyes(gpu.study);
        ready.attachDress(gpu.hero.dress);
        ready.attachSettings(gpu.hero.settings);
        gpu.attachContact(ready);
        Groom groom;
        groom.load(gpu.hero.mesh);
        ready.attachStrands(groom.study);
        TrialScene scene{argv[1],ready,*gpu.contactSkin,*shape};
        scene.run(argv[2]);
        shape->finish();
    }catch(const std::exception& e){fprintf(stderr,"movement test: %s\n",e.what());return 1;}
    }
    return 0;
}
