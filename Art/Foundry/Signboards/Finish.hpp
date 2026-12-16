#pragma once
#include "Chasing.hpp"
namespace orra::sign {
// All pigments are scene-linear diffuse reflectances. Projection and
// illumination belong to the camera and lights, never to the dry sheet.
inline Material tint(Material a,Material b,float v){
    return {mix(a.tint,b.tint,v),mix(a.level,b.level,v),mix(a.rough,b.rough,v),
            mix(a.metal,b.metal,v),mix(a.opacity,b.opacity,v)};
}
inline Material substrate(const Study& s,const Leaf& l,const Wear& m,float x,float y,float t){
    const auto& f=s.finish;
    const float grain=field(l.key,x*.172f,y*.81f);
    const float block=.667f*grain+.333f*m.fibre;
    const float bruise=1.f-.81f*m.checks-.47f*m.notches;
    const float slope=.88f+.19f*grain+.16f*orra::sign::grain(l.key+61u);
    const float grey=.27f+.34f*m.drain+.23f*m.dust;
    const float rough=.67f+.13f*m.fibre+.117f*m.pore;
    const float tool=(m.fibre-.5f)*.12f-.101f*m.notches-.16f*m.checks-.043f*m.pore;
    const float top=.526f+.15f*(grain-.5f)+.047f*m.late+tool;
    const float cloud=bed(l.key^721u,x*1.29f,y*2.62f);
    const float direction=f.support==0||f.support==1||f.support==9?m.fibre:.5f;
    RGB wood=mix(RGB{.093f,.039f,.014f},RGB{.38f,.194f,.072f},block);
    wood=mix(wood,RGB{.19f,.152f,.108f},clip(grey*(.29f+.61f*f.weather)));
    wood=wood*(.83f+.49f*m.fibre-.52f*m.ring)*(1.15f-.45f*m.pore)*max(.047f,bruise);
    Material bare{wood,top,rough,0,1};
    if(f.support==2)bare={RGB{.103f,.096f,.097f}*(.58f+.78f*cloud),.46f+.17f*cloud,.69f,0.f,1};
    if(f.support==11){
        const float stain=.31f*m.ash+.147f*m.drain+.451f*m.peel;
        const float craze=.10f*ease(.78f,.89f,cloud)*ease(.62f,.867f,m.dust);
        return {mix(f.base*(.971f+.054f*cloud),RGB{.216f,.118f,.043f},clip(stain+craze)),
                .61f+.011f*t-.116f*m.bare,.16f+.238f*stain+.215f*craze,0,1};
    }
    if(f.support==10){
        const float pit=ease(.69f,.969f,.56f*cloud+.44f*t);
        return {f.base*(.515f+.761f*cloud+.135f*m.dust-.31f*pit),.47f+.23f*cloud-.14f*pit,
                .804f+.085f*pit-.103f*m.drain,0,1};
    }
    if(f.support==3||f.support==6){
        const float oxide=ease(.236f,.707f,m.rust+.64f*cloud+.224f*m.drain+.14f*t);
        const RGB pigment=mix(RGB{.038f,.017f,.008f},RGB{.31f,.096f,.022f},m.dust);
        bare={mix(RGB{.09f,.081f,.069f},pigment,oxide),.49f+.08f*oxide+.055f*t,.345f+.555f*oxide,.91f*(1.f-oxide),1};
    }
    if(f.support==4||f.support==5){
        const float copper=f.support==4;
        const float patina=ease(.53f,.77f,m.chalk*.27f+.57f*cloud+.45f*m.drain*m.drain+.286f*m.rust);
        const RGB alloy=copper?RGB{.61f,.258f,.11f}:RGB{.71f,.441f,.145f};
        bare={mix(alloy*(.79f+.25f*t-.29f*m.ash),RGB{.041f,.17f,.135f},patina),.54f+.027f*cloud,
              .239f+.52f*patina+.079f*t,.96f*(1.f-patina),1};
    }
    if(f.support==8)bare={RGB{.47f,.416f,.275f}*(.82f+.27f*cloud),.55f+.13f*(m.dust-.5f),.86f,0.f,1};
    if(f.support==7)return {RGB{.76f,.882f,.847f},.47f+.045f*(cloud-.5f),.051f+.183f*m.dust,0,1};
    if(f.support==4||f.support==5||f.support==8||f.support==2)return bare;
    const float chalk=m.chalk*.42f+.032f;
    const RGB sand=RGB{.192f,.133f,.078f}*(.81f+.352f*m.dust);
    const float saw=m.fibre*.36f+.38f*m.fade+.26f*direction;
    const auto base=mix(f.base,RGB{.096f,.106f,.078f},.21f*chalk);
    const auto oil=base*(slope*(.569f+.883f*saw)*(1.f-.403f*m.ring-.205f*m.pore-.32f*m.notches));
    Material finish{oil,top+.094f+.038f*direction+.041f*cloud,.293f+.31f*m.chalk+.144f*t,0,1};
    if(f.support==6){finish.rough=.149f+.118f*m.chalk+.062f*t;finish.level=.62f+.016f*t;}
    Material primer{mix(f.under,sand,.426f*m.fade)*(.716f+.452f*cloud),top+.049f,.651f+.14f*t,0,1};
    auto ground=tint(tint(finish,primer,m.peel),bare,m.bare);
    ground.level+=m.spall*.05f;
    ground.tint=ground.tint*(1.f+.23f*m.spall);
    return ground;
}
struct Print {Material surface;float ink,bare,wear,stain;Ground receiving;};
inline Print evaluate(const Study& s,int px,int py){
    const auto& f=s.finish;
    const float scale=s.width/s.w;
    const float x=(px+.5f)*scale-.5f*s.width,y=((py+.5f)/s.h-.5f)*s.height;
    const Leaf* l=&s.pieces.front();
    float gap=l->gap(x,y);
    for(auto& piece:s.pieces){
        const float d=piece.gap(x,y);
        if(d>gap){l=&piece;gap=d;}
    }
    const U k=f.seed;
    const float dust=hash2(k^0x72490928u,int(floor(x*31.83f)),int(floor(y*31.83f)));
    const auto m=distress(s,*l,x,y,gap,dust);
    auto surface=substrate(s,*l,m,x,y,dust);
    const float haze=field(k+67u,x*.188f,y*.227f);
    // The original fascia inscription can survive in fragments where
    // the overpaint has weathered. The metal layer never inherits that ink.
    if(f.relettered){
        const float prior=s.masks[Former].coverage(px,py);
        const float oldOil=field(k+322u,x*.33f,y*.048f);
        const float scouring=field(k+302u,x*.101f,y*2.143f);
        const float trace=ease(.48f,.78f,.37f*oldOil+.26f*scouring+.24f*haze+.13f*m.fade);
        const float survivor=prior*(1.f-m.bare)*(.0019f+.31f*m.peel+.172f*trace)*f.weather;
        surface.tint=mix(surface.tint,f.under,survivor);
        surface.rough+=.086f*survivor;
        surface.level+=.025f*survivor;
    }
    const float filament=field(k+906u,x*26.2f,y*.815f);
    const float stipple=field(k+722u,x*12.3f,y*13.8f);
    const float nib=field(k+734u,x*1.316f,y*.911f);
    const float brushfield=field(k^237u,x*3.1f,y*4.93f);
    const float pinholes=ease(.844f,.95f,stipple)*(.19f+.51f*m.pore+.3f*nib);
    const float skip=clip(ease(.722f,.865f,.48f*brushfield+.38f*nib+.14f*stipple));
    const float coarse=m.spall*.23f+m.checks+.66f*m.notches;
    const float paint=(f.ink==0 || f.ink==1 || f.ink==3);
    const float wander=paint*(.081f*f.tool+.034f*f.weather);
    const int u=std::clamp(px+int(std::round((.44f*(filament-.5f)+.52f*(nib-.5f)+.44f*(brushfield-.5f))*wander/scale)),0,s.w-1);
    const int v=std::clamp(py+int(std::round((field(k+293u,x*2.29f,y*6.83f)-.5f)*wander*s.h/s.height)),0,s.h-1);
    // Gilding seams follow the order of laying square leaves. No baked
    // highlight. Burnishing mainly alters the microfacet distribution.
    const float slip=7.81f;
    const float band=floor((y+76.f)/slip);
    const float lapX=small((x+.023f*y)/slip+hash2(k,int(band),83));
    const float lapY=small((y-.011f*x)/slip+.6f);
    const float joint=max(line(lapX-.02f,.019f),line(lapY-.011f,.012f));
    const float press=.58f*field(k^2439u,x/.92f,y/.16f)+.42f*filament;
    const float sheetTone=field(k^2151u,x/32.f,y/48.f);
    float ink=0;
    for(int i=CastShadow;i<=Decoration;i++){
        if(mounted(f) && i!=Decoration)continue;
        auto& plate=s.masks[i];
        const float coverage=plate.coverage(u,v);
        if(coverage<=0)continue;
        const float border=1.f-ease(.039f,.417f,plate.distance(u,v));
        const bool foil=(i==GroundInk || i==Decoration)&&(f.ink==1||f.ink==3);
        const bool cut=f.ink==4;
        const float flake=.57f*m.fade+.103f*m.dust+.085f*stipple+.232f*brushfield+
            .092f*border+.046f*joint+.05f*(i==GroundInk)+.133f*m.drain+.36f*coarse;
        const float damage=clip((1.f-.95f*float(cut))*ease(.983f-.232f*f.weather,1.033f-.233f*f.weather,flake));
        const float chip=clip(damage+.236f*coarse+.538f*m.peel+.752f*m.bare+.185f*pinholes+.31f*skip);
        const float dragged=ease(.66f,.965f,filament)*(.124f+.52f*border)*f.tool;
        const float mask=coverage*clip(1.f-chip-dragged);
        const RGB layer=i==CastShadow?f.shade:i==Lining?f.keyline:i==GroundInk?f.legend:f.ornament;
        float metal=foil?.912f:0.f;
        const float level=cut?surface.level-.197f:surface.level+.039f+.024f*press+.026f*border;
        const float rough=foil?.235f+.131f*m.chalk+.105f*press+.074f*joint:.33f+.231f*m.chalk+.135f*filament;
        const float transfer=.71f+.21f*nib+.13f*press+.09f*filament+.097f*sheetTone;
        RGB pigment=layer*transfer;
        if(foil){
            const float beneath=ease(.69f,.885f,m.fade*.29f+.26f*sheetTone+.19f*stipple+.26f*brushfield+.183f*border+.174f*joint);
            pigment=mix(pigment,RGB{.221f,.067f,.014f},beneath);
            metal*=1.f-beneath;
        }
        surface=tint(surface,{pigment,level,rough,metal,1.f},mask);
        ink=max(ink,mask);
    }
    // Oxides originate at iron. The stain can run down across otherwise
    // intact paint, but it does not remove the underlying wood or iron.
    const float salt=clip(m.rust*(.61f+.52f*m.dust));
    const float smut=clip((.25f*m.ash+.14f*m.run+.16f*m.checks+.17f*m.drain)*(1.f-.52f*f.maintenance));
    surface.tint=surface.tint*(1.f-.7f*smut);
    surface.tint=mix(surface.tint,mix(RGB{.085f,.019f,.003f},RGB{.31f,.085f,.012f},m.dust),salt);
    surface.rough=mix(surface.rough,.811f,clip(salt+.53f*smut));
    surface.metal*=1.f-clip(salt+smut);
    const float fleck=.76f*ease(.96f,.999f,dust)*ease(.63f,.878f,brushfield)*(.29f+.54f*m.chalk);
    surface.tint=mix(surface.tint,RGB{.578f,.492f,.341f},fleck);
    surface.level=clip(surface.level+.086f*fleck-.211f*m.edge+.064f*m.lip-.41f*m.gap-.132f*m.iron);
    surface.tint=surface.tint*max(.032f,1.f-.69f*m.gap-.29f*m.edge-.65f*m.checks+.146f*m.lip);
    surface.rough=std::clamp(surface.rough,.018f,.992f);
    if(f.support==7)surface.opacity=ink;
    return {surface,ink,m.bare,m.peel,salt,{l->key,m.pore,m.checks,m.bare,m.edge,m.fibre,l->grain!=0}};
}
}
