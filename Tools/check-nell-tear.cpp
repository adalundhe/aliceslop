// Check the optical response, including optional live aperture log replay.
#include "../AliceSlop/Source/AliceSlop/OrraTearFilm.h"
#include <algorithm>
#include <cassert>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

int main(int argc,char** argv)
{
    using Orra::FTearFilm;
    double BiggestSlope=0.;
    for(int Hz : {30,60,120})
    {
        FTearFilm Eye;
        Eye.Step(0.,10.,true);
        Eye.Step(.1,5.,false);
        Eye.Step(.2,10.,false);
        assert(Eye.Fresh==0.); // looking down alone cannot trigger a wash
        Eye.Step(.3,.01,false);
        Eye.Step(.4,1.7,false);
        assert(Eye.Sealed && Eye.Fresh==0.);
        double PrevRise=0.;
        for(int I=0;I<=2*Hz;++I)
        {
            const double Age=double(I)/Hz;
            Eye.Step(.5+Age,10.,false);
            assert(!Eye.Sealed && Eye.Fresh>=0. && Eye.Fresh<=1.);
            if(I==Hz/2)assert(Eye.Fresh>.53 && Eye.Fresh<.54);
            if(Age>=1.05)assert(Eye.Fresh==0.);
            if(Eye.Fresh>0.)
            {
                assert(Eye.RiseMm>=PrevRise && Eye.RiseMm<=2.);
                PrevRise=Eye.RiseMm;
            }
            assert(Eye.Slope(0.,0.)==0. && Eye.Slope(6.,4.)==0.);
            for(int K=-50;K<400;++K)
                BiggestSlope=std::max(BiggestSlope,std::abs(Eye.Slope(.01*K,5.)));
        }
        Eye.Step(2.6,0.,false);
        Eye.Step(2.7,10.,false);
        Eye.Step(2.8,10.,false);
        assert(Eye.Fresh>.96);
        const double Hold=Eye.Fresh;
        Eye.Step(2.8,10.,false);
        assert(Eye.Fresh==Hold);
        Eye.Step(2.9,10.,true);
        assert(Eye.Fresh==0.);
        Eye.Step(3.,0.,false);
        Eye.Step(0.,10.,false);
        assert(Eye.Fresh==0. && !Eye.Sealed);
    }
    assert(BiggestSlope>.005 && BiggestSlope<.02);
    std::cout<<"30/60/120 Hz passed. Maximum absolute slope "<<BiggestSlope<<"\n";
    if(argc<2)return 0;
    std::ifstream Log(argv[1]);
    std::string Line;
    FTearFilm Eye[2];
    int Frames=0, Releases[2]={}, Wet[2]={}, Signals=0, Active=0;
    while(std::getline(Log,Line))
    {
        const auto Sample=Line.find("YARD_TEAR ");
        if(Sample!=std::string::npos)
        {
            std::istringstream Signal(Line.substr(Sample+10));
            double Time,L,R,Clear,White;
            if(!(Signal>>Time>>L>>R>>Clear>>White) ||
                !(L>=0. && L<=1. && R>=0. && R<=1.))return 4;
            const double Fresh=.5*(L+R);
            if(std::abs(Clear-.055*(1.-.065*Fresh))>.000002 ||
               std::abs(White-.127*(1.-.085*Fresh))>.000002)return 5;
            ++Signals;
            if(Fresh>.05)++Active;
        }
        const auto Pos=Line.find("YARD_LIDS ");
        if(Pos==std::string::npos)continue;
        std::istringstream Row(Line.substr(Pos+10));
        int Frame;
        double Track,Low[2],High[2];
        if(!(Row>>Frame>>Track>>Low[0]>>High[0]>>Low[1]>>High[1]) || Frame!=Frames++)return 2;
        for(int S=0;S<2;++S)
        {
            const bool Closed=Eye[S].Sealed;
            Eye[S].Step(Frame/60.,Low[S]+High[S],Frame==0);
            if(Closed && !Eye[S].Sealed)
            {
                ++Releases[S];
                std::cout<<"Eye "<<S<<" released on "<<Frame<<"\n";
            }
            if(Eye[S].Fresh>0.)++Wet[S];
        }
    }
    std::cout<<Frames<<" frames, post-blink samples "<<Wet[0]<<"/"<<Wet[1]<<"\n";
    if(Signals)
    {
        std::cout<<Signals<<" material reads, "<<Active<<" with freshness >5%\n";
        if(!Active || Signals<Frames)return 6;
    }
    else
    {
        std::cout<<"Historical aperture replay only, no material reads\n";
        if(argc>2)return 7;
    }
    return Releases[0] && Releases[1] && Wet[0] && Wet[1]?0:3;
}
