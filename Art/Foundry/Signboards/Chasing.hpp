#pragma once
#include "Weather.hpp"
// Authored dry corrosion and previous rain on exposed, individual metal letters.
// These describe the received object's history. The live fluid solver supplies
// subsequent wetness and available deposits. No beam or lamp in the colour.
namespace orra::sign {
enum class Alloy:int { None=0, Iron=1, Brass=2, Copper=3, Zinc=4 };
inline bool mounted(const Finish& f){return f.ink==5||f.ink==6;}
inline RGB oxide(int alloy,float ochre) {
    switch(Alloy(alloy)){
    case Alloy::Iron:return mix(RGB{.047f,.012f,.003f},RGB{.361f,.095f,.019f},ochre);
    case Alloy::Brass:return mix(RGB{.036f,.025f,.008f},RGB{.095f,.253f,.193f},ochre);
    case Alloy::Copper:return mix(RGB{.072f,.026f,.008f},RGB{.105f,.331f,.276f},ochre);
    case Alloy::Zinc:return mix(RGB{.137f,.144f,.136f},RGB{.403f,.396f,.35f},ochre);
    case Alloy::None:break;
    }
    throw std::runtime_error("Missing letter metal");
}
struct Casting {Material metal;float loss;};
inline Casting cast(const Study& s,int px,int py,float x,float y) {
    const auto& f=s.finish;
    const auto& face=s.masks[GroundInk];
    const float d=face.distance(px,py);
    const float edge=1.f-ease(.0f,.297f,d);
    const U k=f.seed^0xa95941acu;
    const float ribbons=field(k+13u,x*.157f,y*.491f);
    const float dark=bed(k+28u,x*.683f,y*.811f);
    const float oxideDust=field(k+25u,x*9.42f,y*13.09f);
    const float tide=field(k^821u,x*1.11f,y*.141f);
    const float grain=field(k+975u,x*31.751f,y*32.019f);
    const float longGrind=field(k+7u,x*.251f,y*18.1f);
    const float filed=.17f*ribbons+.57f*longGrind+.26f*grain;
    const float tender=ease(.45f,.97f,.15f*tide+.42f*dark+.27f*ribbons+.16f*oxideDust);
    // Eroded raised edges, filed facets on cut sheet, scale over cast pits.
    const bool castIron=f.alloy==1;
    const float voids=ease(.743f,.962f,.33f*oxideDust+.49f*grain+.18f*dark);
    const float pool=1.f-face.coverage(px, std::max(0,py-int(.175f*s.h/s.height)-1));
    const float spill=f.wetting*(.47f*tide+.21f*pool+.17f*edge+.15f*tender);
    const float roughness=castIron?.449f:f.alloy==4?.331f:.202f;
    const float polish=f.maintenance*(.53f+.47f*filed);
    const float age=f.weather*(castIron?1.15f:.884f);
    const float activity=.37f*dark+.17f*ribbons+.13f*oxideDust+.126f*grain+
             .22f*voids+.109f*edge+.22f*spill+.14f*tender+.071f*f.smoke-.158f*polish;
    const float front=.969f-.37f*age;
    const float bloom=ease(front-.104f,front+.049f,activity);
    const float flakes=ease(front+.018f,front+.112f,activity);
    const float dry=clip(.36f*(1.f-filed)+.43f*age+.146f*edge+.16f*f.smoke-.34f*polish);
    const float cut=castIron?(.28f*grain+.72f*oxideDust):filed;
    const RGB bright=castIron?RGB{.39f,.373f,.346f}:f.alloy==2?RGB{.821f,.512f,.164f}:
                          f.alloy==3?RGB{.754f,.341f,.161f}:RGB{.511f,.513f,.529f};
    const float score=ease(.93f,.977f,longGrind)*ease(.475f,.913f,ribbons);
    const float gleam=.94f+.114f*cut-.64f*dry+.093f*score;
    const float warmth=clip(.31f*dark+.41f*grain+.28f*oxideDust-.311f*(1.f-flakes));
    const auto patina=oxide(f.alloy,warmth);
    const float ash=1.f-.087f*f.smoke*(dark+edge)-.31f*voids;
    const RGB shade=mix(bright*gleam,patina,bloom)*ash;
    const float pit=clip(.511f+.082f*(cut-.5f)+.073f*bloom-.186f*flakes-.205f*voids-.044f*score);
    return {{shade,pit,clip(mix(roughness+.166f*dry+.057f*cut,.681f+.214f*grain,bloom)),.968f*(1.f-bloom),1.f},bloom};
}
// A dimensionless colourant history on a vertical, dry, authored board.
// Integrate the oxide on the fitted faces once, hand it down across each
// cut, and tally colour that the receiver did not retain separately.
// Values below control a proposed prior appearance. There is no new
// live source of rain, mass or damage in these maps.
struct Ground{
    U member;
    float pore,splits,bare,arriss,fibre;
    bool alongY;
};
struct Weathering {
    double release{},absorbed{},escaped{},interrupted{},sideMoment{};
    std::vector<double> from,to;
    std::vector<U> last;
    int w,h;
    float dx,dy;
    explicit Weathering(const Study& s):from(s.w),to(s.w),last(s.w),
        w(s.w),h(s.h),dx(s.width/w),dy(s.height/h){}
    void transfer(float u,int px,double load) {
        const int ix=int(floor(u));
        const double t=double(u)-ix;
        for(int end=0;end<2;++end){
            const int j=ix+end;
            const double paid=load*(end?t:1.-t);
            if(j<0||j>=w)escaped+=paid;
            else {
                to[j]+=paid;
                sideMoment+=paid*double(abs(j-px))*dx;
            }
        }
    }
    void stain(const Study& s,int px,int py,float x,float y,
               const Casting& casting,const Ground& board,Material& back){
        const auto& f=s.finish;
        const auto& shape=s.masks[GroundInk];
        const float covered=shape.coverage(px,py);
        const U base=f.seed^0x0d8552cbu;
        const U slat=board.member^base;
        const bool seam=py+1<h&&last[px]!=board.member;
        last[px]=board.member;
        const double source=double(covered)*casting.loss*dx*dy*f.weather*f.wetting;
        release+=source;
        double carry=from[px]+source;
        if(carry>1.e-16){
            const bool wood=f.support==int(Support::Planed)||f.support==int(Support::Sawn)||f.support==int(Support::Oak);
            const float rough=clip(.37f*back.rough+.39f*board.pore+.53f*board.splits+.27f*board.bare);
            // Flow inside the projection follows the bevel before
            // emerging at the foot. Intact flat enamel sheds readily.
            auto at=[&](int a,int b){return a>=0&&a<w&&b>=0?shape.coverage(a,b):0.f;};
            const int run=max(1,int(.15f/dx+.5f));
            const float e=at(px-run,py)-at(px+run,py);
            const float foot=covered*(1.f-at(px,py-max(1,int(.2f/dy+.5f))));
            const float fillet=clip(board.arriss+.17f*board.splits);
            const float along=board.alongY?y:x;
            const float across=board.alongY?x:y;
            const float growth=field(slat,.37f*along,1.93f*across);
            const float storm=field(base+3u,x*.47f,y*.11f);
            const float runnel=field(base+29u,x*1.18f,y*.277f);
            const float scour=clip(.64f*storm+.46f*runnel-.05f);
            // Rates are per cm. At an open seam only a small part
            // makes the next member. The rest is held or leaves the face.
            const float capture=(.022f+.116f*rough+.165f*fillet+.215f*board.splits)*
                (1.44f-.97f*scour)*(.39f+.93f*growth+.32f*board.fibre);
            const float affinity=wood?1.f:f.support==int(Support::Glass)?.15f:.52f;
            const double paint=carry*(-std::expm1(-double(dy)*capture*affinity*(1.-.94*covered)));
            carry-=paint;absorbed+=paint;
            if(seam){
                const double spent=carry*(.71+.285*double(growth));
                carry-=spent;escaped+=spent;interrupted+=spent;
            }
            if(py==0)escaped+=carry;
            else{
                // Favour troughs in the tooling. Coherent paths coalesce
                // on each member, branch at rough patches and spread
                // faster with the grain at breaches in the finish.
                const float d=.11f;
                const float fall=field(base+29u,(x+d)*1.18f,y*.277f)
                                -field(base+29u,(x-d)*1.18f,y*.277f);
                const float drift=field(base+9u,x*.092f,y*.14f)-.5f;
                const float grainRun=(growth-.5f)*(board.alongY?.19f:.37f);
                const float slope=std::clamp(1.49f*fall+.294f*drift+grainRun+.62f*e*covered,-1.23f,1.23f);
                float joint=wood&&!board.alongY?fillet:0.f;
                const float side=clip(.029f+.173f*rough+.413f*joint+.174f*foot);
                const float span=(.062f+.103f*rough+.38f*joint)*std::sqrt(dy/.045f);
                const float place=px+dy*slope/dx;
                transfer(place,px,carry*(1.-side));
                transfer(place-span/dx,px,carry*.5*side);
                transfer(place+span/dx,px,carry*.5*side);
            }
            const float depot=float(paint/(dx*dy));
            const float breaks=field(slat+1u,x*5.4f,y*5.78f);
            const float colour=clip((.37f+.52f*breaks+.25f*growth)*(-std::expm1(-depot*2.46f)));
            const float tone=clip(.6f*rough+.32f*scour+.33f*breaks-.17f);
            auto pigment=oxide(f.alloy,tone);
            // The blue-black reaction in tannin-rich exposed oak is
            // distinct from orange scale carried over the paint itself.
            if(f.alloy==int(Alloy::Iron)&&f.support==int(Support::Oak))
                pigment=mix(pigment,RGB{.013f,.012f,.017f},clip(board.bare*(.68f+.26f*growth)));
            back.tint=mix(back.tint,pigment,colour);
            back.rough=mix(back.rough,.737f+.159f*rough,colour);
            back.metal*=1.f-colour;
        }
        else escaped+=carry;
        if(px+1==w){
            from.swap(to);
            std::fill(to.begin(),to.end(),0.);
        }
    }
    bool balanced()const{
        return release>=0&&absorbed>=0&&escaped>=0&&interrupted>=0&&sideMoment>=0&&
        std::abs(release-absorbed-escaped)<=std::max(1.e-9,release*1.e-9);
    }
};
} // namespace orra::sign
