#include "Engine/Rigging/Frontier/SideClearance.hpp"
#include <random>
#include <cstdio>
#include <stdexcept>
#include <cmath>
using Path = engine::rigging::frontier::SideClearance;
using Site = Path::Site;
double length(Site p){return std::sqrt(p.along*p.along+p.x*p.x+p.y*p.y);}
int main(){
    std::mt19937 rng(9582);
    std::uniform_real_distribution<double> d(-64.,64.);
    size_t naive=0,checked=0;
    double most=0;
    for(int i=0;i<16000;++i){
        const Site a{d(rng),d(rng),d(rng)};
        const Site b=i%4? Site{d(rng),d(rng),d(rng)} : (i%8? Site{d(rng),a.x,a.y} : a);
        const double r=1.+std::abs(d(rng))*.34;
        Path p,q;
        p.include(a,b,r);
        q.include(b,a,r);
        const auto excess=p.outward(3.);
        if(std::abs(excess-q.outward(3.))>1.e-9) return 1;
        if(p.outward(0.)>excess+1.e-10) return 2;
        if(p.peak< -3. && excess!=0.) return 3;
        const auto moved=p.swing(b,3.,1.);
        most=std::max(most,std::abs(length(moved)-length(b)));
        const auto frozen=p.swing(b,3.,0.);
        if(frozen.x!=b.x||frozen.y!=b.y||frozen.along!=b.along)return 4;
        for(int j=0;j<=200;++j){
            double t=double(j)/200.;
            Site point{std::lerp(a.along,b.along,t)+excess,std::lerp(a.x,b.x,t),std::lerp(a.y,b.y,t)};
            if(length(point)<r-1.e-8)return 5;
            point.along-=excess;
            if(length(a)>r&&length(b)>r&&length(point)<r)++naive;
            ++checked;
        }
    }
    if(most>1.e-11||!naive) return 6;
    Path v;
    if(v.outward(1.)!=0.)return 7;
    try{v.include({},{},0.);return 8;}catch(const std::invalid_argument&){}
    try{(void)v.outward(-1.);return 9;}catch(const std::invalid_argument&){}
    // A long guard can touch with both ends clear. Starting from a
    // known tangent angle, derive the offset in the socket frame.
    double worst = 0.;
    for ( int i = 1; i <= 24; ++i ) {
        const auto target = i * .0125;
        const double drop = 38. + i, radius = 4. + .2 * i;
        const double rise = drop * ( 1. - std::cos( target ) );
        const double middle = drop * std::sin( target ) - radius + .5 * rise * rise / radius;
        const auto cross = [&]( double theta ) {
            Path obstacle;
            const auto dz = drop * ( 1. - std::cos( theta ) );
            const auto du = drop * std::sin( theta ) - middle;
            obstacle.include( {du, -48., dz}, {du, 48., dz}, radius );
            return obstacle;
        };
        const auto arc = Path::opening( 0., .45, cross );
        if ( std::abs( arc - target ) > std::numeric_limits<float>::epsilon() || cross(arc).peak > 1.e-10 ) return 10;
        if ( Path::opening( 0., target * .5, cross ) != target * .5 ) return 11;
        if ( Path::opening( 0., 0., cross ) != 0. ) return 12;
        if ( Path::opening( 3., .45, cross ) < arc ) return 13;
        worst = std::max( worst, std::abs( arc - target ) );
    }
    const auto empty = [](double) { return Path{}; };
    if ( Path::opening( 1., .5, empty ) != 0. ) return 14;
    try { (void)Path::opening( 0., -1., empty ); return 15; } catch (const std::invalid_argument&) {}
    try { (void)Path::opening( -1., .5, empty ); return 16; } catch (const std::invalid_argument&) {}
    try { (void)Path::opening( 0., std::numeric_limits<double>::infinity(), empty ); return 17; } catch (const std::invalid_argument&) {}
    std::printf("24 rotating centres, worst arc difference %.8g rad\n",worst);
    std::printf("%zu points, %zu endpoint-only misses, max length error %.5g\n",checked,naive,most);
}
