// Standalone test of the capture boundary with real controls, city and listener.
namespace {
using Patched = ::game::orra::runtime::CommandCapture;
using Earlier = previous::CommandCapture;
struct SceneFixture {
  const City& city;
  struct { V3 position{}; } rig{};
  ReplyChime chime{};
  combat::ImpactTrack impacts{};
  ambience::FilterTrack filterTrack{};
  float yaw=0, pitch=0;
  const void* log=nullptr;
};
template<class Capture>
static void attach(Capture &take, const SceneFixture &g, const SoundProfile& profile) {
    take.listener.emplace(g.chime, g.impacts, g.filterTrack, profile);
}
template<class Capture>
static void add(Capture& t,const SceneFixture& g) {
    InputFrame input{};
    input.yaw=g.yaw;
    input.root=vec(g.rig.position,0);
    t.inputs.push_back(input);
    if(t.size()%recording::ticksPerFrame==0)t.hear(g);
}
static int compareBoundary() {
    auto reg=::game::orra::runtime::projectRegistry();
    const SoundProfile settings(*reg);
    auto city=std::make_unique<City>();
    const Controls::Profile profile(*reg);
    unsigned badBefore=0,badAfter=0,cases=0,empty=0;
    for (int location:{0,1}) {
        for(int orbit:{0,1}) for(unsigned ticks:{0u,1u,2u,3u,4u,5u,719u,720u,14399u,14400u}){
            auto controls=std::make_unique<Controls>(profile);
            SceneFixture g{*city};
            float base=location?1.08f:0.f;
            g.rig.position=location?V3{334.f,184.f,0.f}:V3{};
            city->lights.clear();
            city->lights.push_back(vec(g.rig.position+V3{-110.f*sinf(base),110.f*cosf(base),settings.game.earHeightCm},1.f));
            auto before=std::make_unique<Earlier>();
            auto after=std::make_unique<Patched>();
            auto silent=std::make_unique<Patched>();
            for(auto *t : {after.get(),silent.get()})t->inputs.reserve(ticks);
            before->inputs.reserve(ticks);
            attach(*before,g,settings);attach(*after,g,settings);
            SoundListener separate(g.chime,g.impacts,g.filterTrack,settings);
            std::vector<SoundMix> replay;
            for(unsigned k=0;k<ticks;++k) {
                g.yaw=base+.09f*sinf(float(k)*.18f);
                add(*before,g);add(*after,g);add(*silent,g);
                if(k+1==ticks||!( (k+1)%recording::ticksPerFrame ))
                    replay.push_back(separate.Scene(g.city,g.rig.position,g.yaw,g.chime,g.impacts,g.filterTrack));
            }
            if(orbit)controls->profile.orbit(g,kPi/controls->profile.dragYawScale,0.f);
            const double quit=10.+double(ticks)/120.;
            controls->start(quit,ticks);
            controls->drainFinal(quit,ticks,[](uint64_t){throw std::runtime_error("Unexpected tick on paused quit");});
            g.log=before.get();before->finish(g);
            g.log=after.get();after->finish(g);
            g.log=silent.get();silent->finish(g);
            need(!g.log&&silent->sound.empty(),"No movie must not emit sound");
            need(before->sound.size()==recording::pictures(ticks)&&after->sound.size()==replay.size(),"length");
            auto cmp=[&](const auto& tape,unsigned &bad){
                for(size_t row=0;row<tape.size();++row)if(tape[row]!=replay[row]){
                    need(row==tape.size()-1,"Earlier completed picture changed");
                    if(!bad) printf("lamp mismatch at command %u, expected stereo %u %u, observed %u %u\n",ticks,
                       replay[row].lampLeft,replay[row].lampRight,tape[row].lampLeft,tape[row].lampRight);
                    ++bad;
                }
            };
            cmp(before->sound,badBefore);cmp(after->sound,badAfter);
            need((replay!=before->sound)==bool(orbit&&(ticks%2)),"Old fault outside predicted window");
            need(replay==after->sound,"Changed audio at output");
            if(ticks==0)++empty;
            ++cases;
        }
    }
    printf("cases %u, empty %u, prior mismatches %u, patched %u, SoundMix %zu bytes\n",cases,empty,badBefore,badAfter,sizeof(SoundMix));
    return badBefore==10 && !badAfter?0:2;
}
}
int main(){
    @autoreleasepool {
      try {return compareBoundary();}
      catch(const std::exception& err){fprintf(stderr,"Failure %s\n",err.what());return 1;}
    }
}
