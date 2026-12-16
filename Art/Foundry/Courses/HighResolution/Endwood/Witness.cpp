// Run against the exact issued library. No Maya or rendering substitutions.
#include "Dispatch.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>

namespace orra::section {
struct EndwoodWitness {
    using Remove=Endwood::Remove;
    static constexpr std::array<Remove,6> modes {
        Remove::Growth,Remove::Rays,Remove::Canals,Remove::Damage,Remove::Pitch,Remove::Rub
    };
    struct Difference {
        unsigned pigment=0,height=0,rough=0;
        void add(Signal p,Signal q) {
            auto code=[](float f) { return int(f*65535.f+.5f); };
            pigment+=code(p.pigment)!=code(q.pigment);
            height+=code(p.height)!=code(q.height);
            rough+=code(p.scatter)!=code(q.scatter);
        }
        unsigned least() const { return std::min({pigment,height,rough}); }
        unsigned most() const { return std::max({pigment,height,rough}); }
    };

    static void require(bool ok, const char* what) {
        if (!ok) throw std::runtime_error(what);
    }
    template<class Test> static void reject(Test run) {
        try { run(); }
        catch (const std::invalid_argument&) {return;}
        throw std::runtime_error("Invalid registration accepted");
    }
    static void section(unsigned slot,unsigned seed,unsigned alternate) {
        const auto* recipe=std::find_if(std::begin(street::records),std::end(street::records),
                                       [slot](const auto& q) {return q.slot==slot;});
        require(recipe!=std::end(street::records),"Missing stock");
        const auto& r=*recipe;
        Spec target{320,320,r.depth,r.spacing,r.inclusion,r.particle,
                    320.f/2048,320.f/2048,seed};
        const Endwood plate(target,slot);
        const Registered issued(target,slot);
        auto other=target;
        other.seed=alternate;
        const Endwood different(other,slot);
        auto fine=target;
        fine.pitchMmX=fine.pitchMmY=320.f/4096;
        const Endwood hi(fine,slot);
        require(plate.trunk.cx!=different.trunk.cx && plate.trunk.cy!=different.trunk.cy,
                "The growth origin failed to follow issue identity");
        require(plate.trunk.cx==hi.trunk.cx && plate.trunk.cy==hi.trunk.cy &&
                plate.years.size()==hi.years.size(),"Sampling density moved growth");
        float minimum=100,maximum=0;
        for (size_t j=0;j<plate.years.size();++j) {
            const auto& y=plate.years[j];
            require(y.edge==hi.years[j].edge && y.late==hi.years[j].late && y.width>y.late,
                    "Unstable or inverted annual profile");
            minimum=std::min(minimum,y.width);
            maximum=std::max(maximum,y.width);
        }
        require(maximum>1.9f*minimum,"Uniform growth");
        reject([&] { (void)Stone(target,slot); });
        reject([&] { (void)Endwood(target,slot==21 ? 22u : 21u); });
        reject([&] { (void)Endwood(target,20); });
        reject([&] { (void)plate.sample(-320001,0); });
        reject([&] { (void)plate.sample(0,320001); });
        reject([&] { auto m=target; m.seed=0; (void)Endwood(m,slot); });
        const auto& bystander=street::records[0];
        const Spec inert{320,320,bystander.depth,bystander.spacing,bystander.inclusion,
                         bystander.particle,320.f/2048,320.f/2048,seed};
        reject([&] { (void)Endwood(inert,bystander.slot); });
        std::array<Difference,6> removed{};
        Difference dispatch,shifted;
        std::array<unsigned,4> split{},rays{};
        std::array<unsigned,6> angles{};
        unsigned bare=0,covered=0;
        constexpr int width=211;
        for (int j=0;j<width;++j) for (int i=0;i<width;++i) {
            const float x=320.f*(i+.5f)/width, y=320.f*(j+.5f)/width;
            const int corner=(x>=160 ? 1 : 0)+(y>=160 ? 2 : 0);
            const auto actual=plate.inspect(x,y,Remove::Nothing);
            const auto detailed=hi.inspect(x,y,Remove::Nothing);
            require(actual.radius==detailed.radius &&
                    actual.directionX==detailed.directionX && actual.directionY==detailed.directionY,
                    "Pitch displaced positional anatomy");
            dispatch.add(actual.surface,issued.sample(x,y));
            shifted.add(actual.surface,different.sample(x,y));
            bare+=actual.exposed>.9f;
            covered+=actual.exposed<.1f;
            split[corner]+=actual.wood.split>.035f;
            rays[corner]+=actual.wood.ray>.045f;
            const float theta=std::atan2(actual.directionY,actual.directionX);
            const int bin=int(std::floor(12.f*theta/Endwood::tau));
            ++angles[(bin+12)%6];
            for (size_t n=0;n<modes.size();++n)
                removed[n].add(actual.surface,plate.inspect(x,y,modes[n]).surface);
        }
        std::printf("slot %u seed %u centre %.3f %.3f mm widths %.4f..%.4f mm "
                    "exposed %u coated %u of %u\n",
                    slot,seed,plate.trunk.cx,plate.trunk.cy,minimum,maximum,bare,covered,
                    unsigned(width*width));
        std::printf("checks by quarter");
        for (unsigned count:split) std::printf(" %u",count);
        std::printf(" rays");
        for (unsigned count:rays) std::printf(" %u",count);
        std::printf(" angle bins");
        for (unsigned count:angles) std::printf(" %u",count);
        std::printf("\n");
        require(dispatch.most()==0,"Wrong production route");
        require(shifted.least()>width*width/2,"Stock seed ineffective");
        for (unsigned count:split) require(count>0,"Lost seasoning checks in one quadrant");
        for (unsigned count:rays) require(count>0,"Lost radial marks in one quadrant");
        for (unsigned count:angles) require(count>width*width/50,"Directional collapse");
        if (slot==21) require(bare==width*width && !covered,"Pitch leaked to dry face");
        else require(covered>width*width/12 && bare>width*width/30,
                     "Intact or exposed pitch disappeared");
        const char* names[]={"growth","rays","canals","loss","pitch","compression"};
        for (size_t n=0;n<modes.size();++n) {
            const auto& d=removed[n];
            std::printf("removed %s changed %u %u %u\n",names[n],d.pigment,d.height,d.rough);
            const bool inertFinish=slot==21 && modes[n]==Remove::Pitch;
            require(inertFinish ? d.most()==0 : d.least()>1,"No independent field response");
        }
    }
};
} // namespace orra::section
int main() {
    if (!std::getenv("ORRA_JOB_FD")) return 1;
    try {
        for (unsigned expected:{21u,22u}) {
            unsigned slot=0,first=0,next=0;
            if (!(std::cin >> slot >> first >> next) || slot!=expected || !first || !next ||
                first==next) throw std::runtime_error("Missing two variation keys");
            orra::section::EndwoodWitness::section(slot,first,next);
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr,"Endwood failed: %s\n",e.what());
        return 1;
    }
    return 0;
}
