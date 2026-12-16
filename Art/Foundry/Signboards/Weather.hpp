#pragma once
#include "Ink.hpp"
namespace orra::sign {
struct Material {
    RGB tint;
    float level,rough,metal,opacity;
};
struct Wear {
    float fibre,ring,late,medulla,checks,notches,pore,chalk,bond,fade,peel,bare,spall,lip,rust,drain,edge,gap,bruise,dust,run,iron,ash;
};
struct Mark {float ink,sheen,emboss;};
inline float vein(float phase,float k){
    float q=small(phase);
    return ease(.24f,.98f,q)*(1.f-ease(.924f,1.f,q))+.155f*line(q-.33f,.047f)*k;
}
inline float tip(float along,float across,float reach,float half,float opening){
    const float r=clip(along/reach);
    return max(0.f,1.f-abs(across)/max(.0001f,half*(1.f-r*r)))*ease(0.f,opening,along)*(1.f-ease(.76f,1.f,r));
}
// Grain follows the local blank. A knot winds both the latewood and the
// open longitudinal checks. Veins continue underneath thin or lifted paint.
inline void cutTimber(const Leaf& l,float x,float y,float edge,float exposure,int pins,Wear& m){
    const U z=l.key;
    float a=x-l.left,b=y-l.bottom,w=l.right-l.left,h=l.top-l.bottom;
    if(l.grain){std::swap(a,b);std::swap(w,h);}
    const float swelling=field(z+1u,a*.05f,b*.11f);
    float branch=0,turn=0,knot=0;
    for(int j=0;j<pins;++j){
        const U salt=z+U(j)*293u;
        const float rx=(.91f+grain(salt+3u)*1.97f)*(l.quarters?.68f:1.13f);
        const float ry=(.57f+grain(salt+4u)*.73f)*(l.quarters?.81f:1.f);
        const float sx=(a-w*(.09f+.37f*grain(salt+5u)+.403f*j))/rx;
        float sy=(b-h*(.1f+.8f*grain(salt+6u)))/ry;
        sy+=.041f*sx+.19f*(swelling-.5f);
        const float rad=length(sx,sy);
        const float d0=rad+.069f*(field(salt+32u,sx*2.f,sy*2.f)-.5f);
        turn+=1.63f*sy*ry/(.63f+.137f*sx*sx+1.55f*sy*sy);
        branch+=line(d0-.762f,.11f)+.46f*line(d0-.91f,.064f);
        knot=max(knot,(1.f-ease(.528f,.79f,d0))*(.62f+.31f*vein(d0*7.f,.85f)));
    }
    const float u=b+turn+.285f*(swelling-.5f)+.15f*(field(z^72u,.079f*a,.42f*b)-.5f);
    const float broad=field(z^31u,a*.084f,u*.663f);
    const float lean=(grain(z)-.5f)*.031f*a;
    const float drawn=u+lean+.052f*field(z+3u,.32f*a,u*1.49f)+.011f*field(z+7u,a*1.055f,u*7.19f);
    const float period=(l.quarters?3.61f:2.73f)+1.63f*grain(z^33u);
    // The saw crosses a long tapering log. The pith sits out of plane.
    // A different transverse cut and cant for each blank makes annual
    // boundaries turn with the knot without repeating an ellipse in 2D.
    const float through=(.084f+.72f*grain(z+309u))*h;
    const float taper=(.019f+.061f*grain(z+304u))*(grain(z+375u)<.5f?1.f:-1.f);
    const float crown=(grain(z+229u)*1.61f-.329f)*h;
    const float offset=a-w*(.16f+.69f*grain(z+715u));
    const float pith=through+offset*taper+.32f*(swelling-.5f);
    const float cutLine=drawn-crown+.44f*(field(z+380u,a*.021f,b*.066f)-.5f);
    const float radial=l.quarters?drawn:length(pith,cutLine);
    const float strata=field(z+192u,radial*.58f,a*.017f);
    const float phase=period*radial+.72f*strata+.243f*broad+.068f*field(z,.991f*a,drawn*2.3f);
    const float late=vein(phase,broad)*(.34f+.69f*strata);
    const float longWave=field(z^157u,.127f*a,u*6.46f);
    const float cut=field(z+53u,.413f*a,drawn*16.2f);
    const float pore=field(z+38u,3.067f*a,drawn*26.f);
    m.late=late;
    m.ring=clip(.63f*late+.39f*branch+.66f*knot);
    m.fibre=.33f*longWave+.41f*cut+.26f*pore;
    m.medulla=field(z+18u,.64f*a,drawn*3.99f);
    const float rays=field(z+198u,.334f*a,drawn*8.04f+.254f*late);
    m.fibre+=ease(.64f,.94f,m.medulla)*ease(.44f,.81f,rays)*.28f-.031f;
    m.pore=clip((.46f+.67f*late)*ease(.53f,.96f,pore)+.56f*branch);
    // Lengthwise shakes propagate from a local origin. Thresholding each
    // length independently keeps the opposite end of the board intact.
    float checks=0,gash=0;
    const float when=.22f+.78f*exposure;
    for(int j=0;j<6;++j){
        U q=z+U(j)*45391u;
        const bool back=j%2==1;
        const float x0=(j<2?.0f:.11f+.66f*grain(q+701u))*w;
        const float t=(back?w-a:a)-x0;
        const float reach=(3.0f+grain(q+702u)*.39f*w)*when;
        if(t<0||t>=reach)continue;
        const float start=(.024f+.949f*grain(q+612u))*h;
        float along=drawn-start+(.5f-grain(q+720u))*.025f*t;
        const float width=(.021f+grain(q+713u)*.093f)*when;
        const float hit=tip(t,along,reach,width,j<2?.33f:1.26f);
        const float fork=tip(t-reach*.293f,along+.042f*(t-reach*.293f),reach*.35f,width*.48f,.537f);
        checks=max(checks,max(hit,fork));
        gash=max(gash,tip(t,along,reach,width*3.4f,1.31f)*(.4f+.77f*longWave));
    }
    m.checks=clip(max(checks,.76f*ease(.82f,.98f,longWave)*ease(.1f,.8f,broad)*when));
    m.notches=clip(.28f*gash+.24f*branch+.51f*knot+.20f*edge*(.19f+.81f*broad));
}
// Material loss is biased by water entry, cut end-grain, unsupported
// joints and the actual fastener pattern. The same cracks can cross ink
// and ground, while a failed letter coat alone should reveal sound paint.
inline Wear distress(const Study& s,const Leaf& l,float x,float y,float gap,float noise){
    const auto& f=s.finish;U z=l.key,k=f.seed;
    Wear m{};
    const float outside=min(.5f*s.width-abs(x),.5f*s.height-abs(y));
    const float de=min(gap,outside);
    const float top=s.height*.5f-y;
    const float bottom=s.height*.5f+y;
    const float side=s.width*.5f-abs(x);
    const float runoff=field(k+6u,x*1.56f,y*.122f);
    const float bead=field(k+930u,x*5.31f,y*.357f);
    const float sheet=field(k^233u,x*.219f,y*.045f);
    const float wide=bed(k+230u,.083f*x,.189f*y);
    const float wash=bed(k^619u,x*.479f,y*.719f);
    const float scale=bed(z^17u,x*1.37f,y*2.56f);
    const float scale2=field(z^44u,x*6.4f,y*12.37f);
    const float surface=field(z+178u,x*14.23f,y*14.75f);
    float flow=0,salt=0,seat=0;
    for(auto p:s.iron){
        const float dx=x-p.x,dy=y-p.y;
        const U pin=hash(k^std::bit_cast<U>(p.x)^hash(std::bit_cast<U>(p.y)));
        const float r2=dx*dx+dy*dy,reach=p.radius*9.f+1.2f;
        if(r2<reach*reach){
            const float d=sqrt(r2)-p.radius;
            seat=max(seat,line(d,p.radius*.69f));
            if(p.metal==1)salt=max(salt,clip(1.f-d/(reach*(.37f+.59f*grain(pin))))*(.48f+.69f*wash)*(.51f+.68f*grain(pin+7u)));
        }
        if(p.metal==1&&dy<0.f&&abs(dx)<4.f){
            const float dy0=-dy;
            const float t=dy0/(3.f+grain(pin+67u)*34.f);
            const float drift=(.5f-grain(pin+719u))*min(dy0,24.f)*.067f;
            const float swirl=(field(pin,dx*.42f+x*.13f,y*.211f)-.5f)*.406f+drift;
            const float width=(p.radius*(.33f+1.86f*grain(pin+109u))+.091f)*(1.f-.66f*clip(t));
            const float rust=clip(1.f-t)*(.32f+.83f*bead)*(.448f+.641f*grain(pin+294u));
            const float trail=line(dx+swirl,width)+.3f*line(dx+swirl*.52f+.83f*width,width*2.73f);
            flow=max(flow,rust*trail);
        }
    }
    m.gap=1.f-ease(.004f,.065f,de);
    m.edge=1.f-ease(.055f,.46f,de);
    m.lip=line(de-.246f,.186f);
    const float raw=.47f*scale+.268f*wash+.162f*scale2+.10f*surface;
    m.bruise=clip(1.f-ease(.18f,1.3f+.89f*noise,side));
    m.drain=clip((ease(.34f,.965f,sheet)*(.41f*bead+.56f*runoff))+
        .316f*line(bottom,.97f+2.6f*sheet)+.38f*line(top,.46f+1.63f*runoff));
    m.run=clip(f.wetting*(.41f*runoff+.512f*sheet+.35f*bead)*ease(.54f,.941f,runoff));
    m.ash=clip(f.smoke*(.256f+.69f*wide+.167f*wash+.197f*line(top,1.8f+8.22f*sheet)));
    m.dust=clip(.41f*surface+.26f*wide+.33f*noise);
    m.rust=clip((.68f*salt+.89f*flow)*f.wetting*(.27f+1.19f*f.weather-.39f*f.maintenance));
    m.iron=clip(seat);
    const bool wood=f.support==0||f.support==1||f.support==9;
    if(wood)cutTimber(l,x,y,m.edge,f.weather,int(grain(l.key+20393u)*(f.maintenance>.7f?1.2f:2.49f)),m);
    else{
        m.fibre=surface;m.medulla=scale;m.ring=0;
        m.pore=ease(.67f,.997f,noise);
    }
    // Small disbonded islands coalesce at the broken or exposed
    // arris. Carrier and pigment share the field of lost adhesion.
    const float nearJoin=1.f-ease(.0f,1.94f+1.8f*wash,de);
    const float door=1.f-ease(0.f,4.52f,bottom);
    m.fade=clip(.32f*wide+.43f*wash+.25f*scale);
    m.chalk=clip((.34f+.59f*m.fade-.33f*m.ash+.38f*m.drain)*f.weather);
    const float split=m.checks*.56f+m.notches*.31f;
    float load=.395f*raw+.235f*wide+.071f*m.fibre+.021f*noise+.098f*m.run+.06f*m.ring+.2f*wash;
    load+=nearJoin*(.075f+.136f*scale)+.108f*m.edge+.043f*door+.11f*m.bruise+.103f*seat+.127f*salt+split;
    load+=.174f*ease(.43f,.81f,wash)*ease(.35f,.78f,wide)+.061f*m.bruise;
    const float resistance=1.134f-.491f*f.weather+.164f*f.maintenance;
    const float fracture=load-resistance;
    m.bond=fracture;
    m.peel=ease(-.025f,.025f,fracture);
    m.bare=ease(.047f,.085f,fracture);
    m.spall=line(fracture,.021f)*(.4f+.58f*noise);
    return m;
}

} // namespace orra::sign
