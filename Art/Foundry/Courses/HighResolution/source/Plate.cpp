// Read the actual dry-stock signal at exact chart centres. No image writes.
#include "Dispatch.hpp"
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>

namespace {
using namespace orra::section;
void check( bool exact, const char* why ) {
    if ( !exact ) throw std::runtime_error( why );
}
float delta( Signal a, Signal b ) {
    return std::max({std::abs(a.height-b.height),std::abs(a.scatter-b.scatter),std::abs(a.pigment-b.pigment)});
}
template<class Test> void invalid( Test&& execute ) {
    try { execute(); }
    catch ( const std::invalid_argument& ) { return; }
    throw std::runtime_error( "Accepted a missing or unsupported material property" );
}

void sanity() {
    unsigned stockCount=0;
    for ( const auto& r : street::records ) {
        Spec base{320,320,r.depth,r.spacing,r.inclusion,r.particle,320.f/2048,320.f/2048,63973u};
        const unsigned slot=r.slot;
        check(street::parse( "street-"+std::to_string(slot) )==slot,"Selection");
        for ( auto p : { &Spec::widthMm, &Spec::heightMm, &Spec::spacingMm, &Spec::reliefMm,
                         &Spec::inclusionMm, &Spec::toothMm, &Spec::pitchMmX, &Spec::pitchMmY } ) {
            for ( float bad : {0.f, .099f, std::numeric_limits<float>::quiet_NaN()} ) {
                auto changed=base;
                changed.*p=bad;
                invalid([&](){ (void)Registered(changed,slot); });
            }
        }
        auto blank=base;
        blank.seed=0;
        invalid([&](){ (void)Registered(blank,slot); });
        for( unsigned bad : {7u,9u,24u,32u,92u} ) invalid([&](){ (void)Registered(base,bad); });
        Registered master(base,slot), twin(base,slot);
        auto different=base;
        different.pitchMmX=different.pitchMmY=320.f/4096;
        Registered fine(different,slot);
        different=base;
        different.seed+=14;
        Registered neighbour(different,slot);
        invalid([&](){ (void)master.sample(0.f,std::numeric_limits<float>::infinity()); });
        invalid([&](){ (void)master.sample(std::numeric_limits<float>::quiet_NaN(),1.f); });
        float maximum=0.f, seam=0.f;
        double pitch=0., alt=0.;
        Signal low{1,1,1}, high{0,0,0};
        constexpr int samples=57;
        for ( int j=0;j<samples;++j ) {
            const float y=320.f*(float(j)+.5f)/samples;
            seam=std::max({seam,delta(master.sample(0.f,y),master.sample(320.f,y)),
                            delta(master.sample(y,0.f),master.sample(y,320.f))});
            for ( int i=0;i<samples;++i ) {
                const float x=320.f*(float(i)+.5f)/samples;
                Signal a=master.sample(x,y);
                maximum=std::max(maximum,delta(a,twin.sample(x,y)));
                pitch+=delta(a,fine.sample(x,y));
                alt+=delta(a,neighbour.sample(x,y));
                for ( auto prop : { &Signal::height,&Signal::scatter,&Signal::pigment } ) {
                    check(a.*prop>=0.f && a.*prop<=1.f,"Invalid signal");
                    low.*prop=std::min(low.*prop,a.*prop);
                    high.*prop=std::max(high.*prop,a.*prop);
                }
            }
        }
        pitch/=samples*samples;
        alt/=samples*samples;
        std::printf("slot %2u, body range %.4f, relief %.4f, scatter %.4f, copy %.7g, seam %.7g, 2K/4K %.5f, alternative %.5f\n",
                    slot, high.pigment-low.pigment,high.height-low.height,high.scatter-low.scatter,
                    maximum,seam,pitch,alt);
        check(maximum==0.f && seam==0.f,"Unstable repeat");
        check(alt>.025 && pitch<alt,"Lost placement or unregistered detail");
        for ( auto prop : { &Signal::height,&Signal::scatter,&Signal::pigment } ) {
            check(high.*prop-low.*prop>.11f,"Missing channel response");
        }
        ++stockCount;
    }
    for ( const char* bad : {"","street-","street-2a","street-02","Street-1","street-+1","street-100"} )
        invalid([&](){ (void)street::parse(bad); });
    check(stockCount==23,"Missed an exposed street material");
    std::printf("%u materials, %u adverse cases and %u paired positions. Descriptor only.\n",
                stockCount,stockCount*32u+7u,stockCount*57u*57u);
}

void read() {
    Spec s{};
    unsigned slot,side,count;
    check(bool(std::cin>>slot>>side>>count>>s.seed>>s.widthMm>>s.heightMm>>s.reliefMm>>
                          s.spacingMm>>s.inclusionMm>>s.toothMm),"Invalid probe");
    check(count>=100 && count<=16384 && (side==2048 || side==4096),"Unsupported shot");
    s.pitchMmX=s.widthMm/float(side);
    s.pitchMmY=s.heightMm/float(side);
    const Registered stone(s,slot);
    auto q=[](float x) { return unsigned(x*65535.f+.5f); };
    for ( unsigned i=0;i<count;++i ) {
        unsigned x,y;
        check(bool(std::cin>>x>>y)&&x<side&&y<side,"Unsupported address");
        const auto a=stone.sample( (float(x)+.5f)*s.pitchMmX, (float(y)+.5f)*s.pitchMmY );
        std::cout<<x<<' '<<y<<' '<<q(a.pigment)<<' '<<q(a.height)<<' '<<q(a.scatter)<<'\n';
    }
}
}
int main(int argc,char** argv) {
    if (!std::getenv("ORRA_JOB_FD")) return 1;
    try {
        if (argc==1) sanity();
        else if (argc==2 && std::string(argv[1])=="--read") read();
        else return 2;
    }
    catch (const std::exception& e) {
        std::fprintf(stderr,"Dry stock failed: %s\n",e.what());
        return 1;
    }
}
