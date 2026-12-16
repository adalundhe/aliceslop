// Source-only witnesses. A separate Maya process issues the real PNT2 chart.
#include "Dispatch.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>

namespace orra::section {
struct ScarpWitness {
    using Omit=Scarp::Omit;
    static constexpr std::array<Omit,6> removed {
        Omit::Spar,Omit::Flakes,Omit::Pluck,Omit::Spall,Omit::Split,Omit::Rub
    };
    static void expect(bool b,const char* reason) {
        if (!b) throw std::runtime_error(reason);
    }
    template<class F> static void deny(F f) {
        try { f(); } catch (const std::invalid_argument&) { return; }
        throw std::runtime_error("Malformed granite accepted");
    }
    static float distance(Signal a,Signal b) {
        return std::max({std::abs(a.pigment-b.pigment),std::abs(a.height-b.height),std::abs(a.scatter-b.scatter)});
    }
    struct Count {
        unsigned p=0,h=0,s=0;
        double fall=0.,rise=0.,rough=0.;
        void compare(Signal a,Signal b) {
            // The printed raw field stores two bytes per input axis.
            auto code=[](float v) {return int(v*65535.f+.5f);};
            p+=code(a.pigment)!=code(b.pigment);
            h+=code(a.height)!=code(b.height);
            s+=code(a.scatter)!=code(b.scatter);
            fall+=std::max(0.f,b.height-a.height);
            rise+=std::max(0.f,a.height-b.height);
            rough+=a.scatter-b.scatter;
        }
    };
    static void run(unsigned seed,unsigned other) {
        const auto* it=std::find_if(std::begin(street::records),std::end(street::records),
                                    [](const auto& row) {return row.slot==2u;});
        expect(it!=std::end(street::records),"GreySett removed");
        for (const auto& r: street::records) {
            expect(Scarp::owns(r.slot)==(r.slot==2u),"Foreign ownership");
            if (r.slot==2u) continue;
            Spec t{320,320,r.depth,r.spacing,r.inclusion,r.particle,.15625f,.15625f,seed};
            deny([&](){(void)Scarp(t,r.slot);});
        }
        for (int side : {2048,4096}) {
            const float pitch=320.f/float(side);
            Spec s{320,320,it->depth,it->spacing,it->inclusion,it->particle,pitch,pitch,seed};
            const Scarp source(s,2);
            const Registered issued(s,2);
            const Stone original(s,2);
            Spec t=s;
            t.seed=other;
            const Scarp neighbour(t,2);
            t=s;
            t.pitchMmX=t.pitchMmY=320.f/float(side==2048?4096:2048);
            const Scarp alternate(t,2);
            for (auto field:{&Spec::widthMm,&Spec::heightMm,&Spec::reliefMm,&Spec::spacingMm,
                            &Spec::inclusionMm,&Spec::toothMm,&Spec::pitchMmX,&Spec::pitchMmY}) {
                t=s;
                t.*field*=1.125f;
                deny([&](){(void)Scarp(t,2);});
            }
            deny([&](){(void)source.sample(std::numeric_limits<float>::infinity(),1.f);});
            deny([&](){(void)source.sample(10.f,std::numeric_limits<float>::quiet_NaN());});
            t=s;
            t.seed=0;
            deny([&](){(void)Scarp(t,2);});
            std::array<Count,6> counts{};
            double fine=0,variation=0,old=0,wrapped=0,nearby=0;
            constexpr unsigned n=32768;
            auto point=[&](float z){return (std::floor(float(side)*z)+.5f)*pitch;};
            for (unsigned i=0;i<n;++i) {
                const float x=point(bench::fraction(7u+i*2u));
                const float y=point(bench::fraction(8u+i*2u));
                const Signal a=issued.sample(x,y);
                expect(distance(a,source.sample(x,y))==0.f,"Lost Maya selection");
                variation+=distance(a,neighbour.sample(x,y));
                old+=distance(a,original.sample(x,y));
                fine+=distance(a,alternate.sample(x,y));
                for (size_t j=0;j<counts.size();++j)
                    counts[j].compare(a,source.read(x,y,removed[j]));
                if (i<2048) {
                    expect(distance(source.sample(320,y),source.sample(0,y))==0 &&
                           distance(source.sample(x,320),source.sample(x,0))==0,"UV seam");
                    // Actual last/first pixel steps compared with interior steps.
                    wrapped+=distance(source.sample(320-.5f*pitch,y),source.sample(.5f*pitch,y))+
                             distance(source.sample(x,320-.5f*pitch),source.sample(x,.5f*pitch));
                    nearby+=distance(a,source.sample(x+pitch,y))+distance(a,source.sample(x,y+pitch));
                }
            }
            std::printf("%d pitch %.5f repeat/inner %.6f other pitch %.6f other seed %.6f parent %.6f\n",
                        side,pitch,wrapped/nearby,fine/n,variation/n,old/n);
            expect(nearby>0 && wrapped>nearby*.2 && wrapped<nearby*3.,"Physical chart border discontinuity");
            expect(variation>.05*n && old>.05*n && fine<.35*variation,"Variation or registration lost");
            for (size_t j=0;j<counts.size();++j) {
                const auto& c=counts[j];
                std::printf("omission %u of %u changed pigment %u section %u scatter %u fall %.4f lift %.4f rough %.4f\n",
                            unsigned(j),n,c.p,c.h,c.s,c.fall,c.rise,c.rough);
                expect(c.p>20 && c.h>20 && c.s>20,"Detached feature lost a channel");
                if (j>=2 && j<=4)
                    expect(c.fall>0 && c.rise==0 && c.rough>0,"Loss must lower and roughen the dry face");
                if (j==5) expect(c.rough<0,"Polish failed to soften dry roughness");
            }
        }
    }
};
}
int main() {
    if (!std::getenv("ORRA_JOB_FD")) return 2;
    try {
        unsigned seed=0,other=0;
        if (!(std::cin>>seed>>other) || seed==0 || seed==other) return 2;
        orra::section::ScarpWitness::run(seed,other);
    } catch(const std::exception& e) {
        std::fprintf(stderr,"Granite probe: %s\n",e.what());
        return 1;
    }
}
