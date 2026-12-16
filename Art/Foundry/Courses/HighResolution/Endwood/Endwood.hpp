#pragma once
#include "Stone.hpp"
#include <array>

// Interior of a cross-cut block at the dry course press. All lengths are mm.
// The chart owns rays, resin, internal seasoning checks, torn ends and the
// condition of an existing pitch finish. Joints, missing block corners,
// wheel contact, rain, dirt and losses after placement have separate owners.
namespace orra::section {

class Endwood {
    using Run = bench::Run;
    using Field = bench::Field;
    using Recipe = street::Recipe;
    static constexpr float span = 320.f;
    static constexpr float tau = 6.283185307179586f;
    static constexpr float scale = span/tau;
    static constexpr float mmToRad = tau/span;

    static Recipe timber(const Spec& s, unsigned slot) {
        const auto registered = street::registration(s,slot);
        if (!((slot==21u && registered.fabric==street::Fabric::Endgrain) ||
              (slot==22u && registered.fabric==street::Fabric::PitchWood)))
            throw std::invalid_argument("Unregistered transverse block");
        return registered;
    }

    const Recipe recipe;
    const float pitch;
    const bool sealed;
    Field bow, crook, response, burr, splinter, fibres, fleck, polish, crazing;
    bench::Bed marks;

    // A smooth periodic extension of a transverse section. The nominal
    // centre, eccentricity and two asymmetric lobes change with each issue.
    // A ring has a single radius across the cut. Its apparent width also
    // changes around the stem. Never interpolate colours of unrelated cuts
    // across a seam. At a stationary point of the periodic extension the
    // unresolved ring family recedes into crushed end fibres.
    struct Trunk {
        float cx,cy,a,b,skew,swell,flat,tilt,sap,sapWidth;
    } trunk{};
    struct Axis {
        float radius, dx, dy, gradient;
    };
    Axis axis(float x,float y) const {
        const float u = (x-trunk.cx)*mmToRad, v = (y-trunk.cy)*mmToRad;
        const float cu = std::cos(u), cv = std::cos(v);
        const float su = std::sin(u), sv = std::sin(v);
        const float a = 1.f-cu, b = 1.f-cv;
        const float q = std::max(0.f,trunk.a*a + trunk.b*b + trunk.skew*su*sv -
                                  trunk.flat*a*b + trunk.swell*su*b + trunk.tilt*sv*a);
        const float rq = std::sqrt(2.f*q + .736f*q*q);
        const float dq = (1.f+.736f*q)/std::max(rq,.0001f);
        const float dx = dq*((trunk.a-trunk.flat*b+trunk.tilt*sv)*su +
                             (trunk.skew*sv+trunk.swell*b)*cu);
        const float dy = dq*((trunk.b-trunk.flat*a+trunk.swell*su)*sv +
                             (trunk.skew*su+trunk.tilt*a)*cv);
        return {scale*rq,dx,dy,std::sqrt(dx*dx+dy*dy)};
    }

    // Width persistence across consecutive years, one or two narrow years
    // after a setback, occasional weaker return within a growth interval.
    // The steep edge of each dark band faces the *next* earlywood.
    struct Year {
        float edge,width,late,contrast,hue,second;
    };
    std::vector<Year> years;
    void grow(Run& gen) {
        trunk.cx = gen.value(0,span);
        trunk.cy = gen.value(0,span);
        trunk.a = gen.value(.79f,1.23f);
        trunk.b = gen.value(.85f,1.17f);
        trunk.skew = gen.value(-.29f,.29f);
        trunk.swell = gen.value(-.127f,.127f);
        trunk.flat = gen.value(.071f,.187f);
        trunk.tilt = gen.value(-.13f,.13f);
        trunk.sap = gen.value(87.f,156.f);
        trunk.sapWidth = gen.value(17.f,32.f);
        float edge=0, drift=gen.value(.88f,1.12f);
        int setback=0;
        while (edge<400.f) {
            drift = std::clamp(.74f*drift+.26f+gen.value(-.235f,.235f),.68f,1.4f);
            if (!setback && gen.count(0,16)==0) setback=gen.count(1,3);
            const float vigour = setback ? gen.value(.41f,.78f) : gen.value(.67f,1.51f);
            if (setback) --setback;
            const float width = std::clamp(recipe.inclusion * drift * vigour *
                                           bench::mix(1.01f,.60f,bench::ramp(21.f,150.f,edge)),.76f,6.28f);
            edge+=width;
            const float late=std::max(.20f,width*gen.value(.145f,.365f));
            const float contrast=gen.value(.49f,1.01f);
            const float hue=gen.value(-1,1);
            const float second=width>2.1f && gen.count(0,7)==0 ? gen.value(.19f,.57f) : 0.f;
            years.push_back({edge,width,late,contrast,hue,second});
        }
    }

    struct Wood {
        float density, tone, late, ray, duct, bore, split, lip, splinter, bruise, rub, scratch;
    };
    void rings(Wood& q, const Axis& axisAt, float radius, float local) const {
        using namespace bench;
        const auto it=std::lower_bound(years.begin(),years.end(),radius,
                                       [](const Year& y,float d) { return y.edge<d; });
        // Asymmetry and the periodic extent bound the cut to under 400 mm.
        const Year& y=*it;
        const float inward=y.edge-radius;
        const float outward=y.width-inward;
        const float transition=std::max(.036f,pitch*axisAt.gradient*.77f);
        const float shoulder=y.late*(1.f+.24f*local);
        const float main=(1.f-ramp(shoulder*.24f,shoulder*1.24f+transition,inward))*
                         ramp(-transition,transition,inward);
        const float echo=y.second*band(outward-.42f*y.width,.034f*y.width,.072f*y.width+transition);
        const float visible=ramp(.17f,.68f,axisAt.gradient)*ramp(.74f,4.2f,radius);
        float density=y.contrast*(main+echo);
        float late=main;
        float tone=y.hue;
        if (it!=years.begin() && outward<transition) {
            const auto& previous=*(it-1);
            const float tail=1.f-ramp(-transition,transition,outward);
            density+=previous.contrast*tail;
            late+=tail;
            tone=mix(tone,previous.hue,tail);
        }
        if (inward<transition && it+1!=years.end())
            tone=mix(tone,(it+1)->hue,1.f-ramp(-transition,transition,inward));
        q.density=visible*density;
        q.tone=visible*tone;
        q.late=visible*late;
    }

    enum Kind : unsigned { Ray, Canal, Check, Break, Crush, Skid, Scrape };
    // Compact rays and cracks are oriented by the transverse section at
    // their own root. Neighbouring groups terminate at different annuli.
    void cut(Run& gen) {
        const auto place=[&]() { return gen.value(0,span); };
        const auto strike=[&](Kind kind,float x,float y,float a,float b,float angle,float k) {
            marks.strike(kind,x,y,a,b,angle,k,gen.value(-1,1));
        };
        const auto direction=[&](float x,float y) {
            const auto base=axis(x,y);
            return std::atan2(base.dy,base.dx);
        };
        for (unsigned i=0;i<11380u;++i) {
            const float x=place(), y=place();
            const float angle=direction(x,y);
            const float ex=std::cos(angle), ey=std::sin(angle);
            const float strength=gen.value(.23f,.96f), reach=gen.value(.76f,3.87f);
            const int count=gen.count(1,4);
            for (int j=0;j<count;++j) {
                const float along=gen.value(-.87f,.87f)*reach;
                const float side=.26f*j+gen.value(-.055f,.055f);
                const float extent=reach*gen.value(.44f,1.06f);
                strike(Ray,x+ex*along-ey*side,y+ey*along+ex*side,
                       extent,.35f,angle+gen.value(-.064f,.064f),strength);
            }
        }
        // Small resin canals, with a pale edge and sometimes a filled
        // centre. Some are doubled. A hardwood vessel lattice would read
        // incorrectly here. Their visibility depends on the adjacent band.
        for (unsigned i=0;i<8200u;++i) {
            const float x=place(), y=place(), angle=gen.value(0,tau);
            const float a=recipe.particle*gen.value(1.57f,2.35f);
            strike(Canal,x,y,a,a*.89f,angle,gen.value(.47f,1.f));
            if (gen.count(0,12)==0)
                strike(Canal,x+.27f*std::cos(angle),y+.27f*std::sin(angle),
                       a*.82f,a*.78f,angle,gen.value(.47f,.93f));
        }
        const int failures=int(52.f+113.f*recipe.pore);
        for (int i=0;i<failures;++i) {
            float x=place(), y=place();
            const float severity=gen.value(.42f,1.f);
            const float wide=gen.value(.28f,1.41f)*severity;
            // Occasional short separations along rather than across a band.
            const bool shake=gen.count(0,7)==0;
            const float turn=shake ? .25f*tau : 0.f;
            float angle=direction(x,y)+turn;
            const int n=shake ? gen.count(1,4) : gen.count(3,10);
            for (int j=0;j<n;++j) {
                const float t=(j+.5f)/n;
                const float reach=gen.value(1.1f,4.9f);
                const float aperture=wide*(.24f+2.7f*t*(1.f-t));
                const float da=direction(x,y)+turn-angle;
                angle+=.57f*std::sin(da)+gen.value(-.099f,.099f);
                const float ex=std::cos(angle), ey=std::sin(angle);
                strike(Check,x+ex*reach,y+ey*reach,reach*1.16f,.45f+aperture,angle,severity);
                if (gen.count(0,6)==0) {
                    const float twig=angle+gen.value(-.51f,.51f);
                    strike(Check,x+std::cos(twig)*reach,y+std::sin(twig)*reach,
                           reach*1.16f,.39f+.31f*aperture,twig,severity*.78f);
                }
                if (gen.count(0,4)==0) {
                    const float width=gen.value(.48f,2.34f)*severity;
                    strike(Break,x,y,reach,width,angle+.13f,severity);
                }
                x+=2.f*reach*ex;
                y+=2.f*reach*ey;
            }
        }
        // Broad, overlapping compressed patches with individual frayed
        // scratches. No roadway direction or contact history is baked in.
        const int events=int(37.f+recipe.tools*69.f);
        for (int n=0;n<events;++n) {
            const float x=place(),y=place(),angle=gen.value(0,tau);
            const float ex=std::cos(angle),ey=std::sin(angle);
            const float reach=gen.value(.13f,.61f)*recipe.spacing;
            const float depth=gen.value(.39f,.97f);
            const float width=gen.value(.21f,.84f)*reach;
            strike(Crush,x,y,reach,width,angle,depth);
            const int count=gen.count(3,19);
            for (int j=0;j<count;++j) {
                const float u=gen.value(-1,1)*reach,v=gen.value(-1,1)*width;
                const float a=x+u*ex-v*ey,b=y+u*ey+v*ex;
                const float nick=gen.value(.17f,.84f)*reach;
                const float skew=angle+gen.value(-.17f,.17f);
                if (j%4==0) {
                    const float breadth=gen.value(.31f,.94f)*width;
                    strike(Skid,a,b,nick,breadth,skew,depth);
                }
                strike(Scrape,a,b,nick,.53f,skew,depth);
                if (gen.count(0,4)==0) {
                    const float chip=gen.value(.35f,1.65f);
                    strike(Break,a,b,chip*1.71f,chip,direction(a,b),depth);
                }
            }
        }
    }
    void details(Wood& q,float x,float y,float fibre,float tiny,float variation) const {
        using namespace bench;
        marks.visit(x,y,[&](const Mark& m,float u,float v) {
            const float along=1.f-u*u;
            const float taper=ramp(0.f,.41f,along);
            const float k=m.strength;
            switch (m.kind) {
            case Ray: {
                const float p=v+.13f*variation+.09f*m.trait*u*u;
                const float width=.146f+.068f*m.trait;
                const float fade=std::max(.104f,pitch*1.77f);
                const float a=band(p,width,fade)*std::min(1.f,1.8f*width/fade);
                q.ray=std::max(q.ray,k*taper*a);
                break;
            }
            case Canal: {
                const float radius=std::sqrt(u*u+v*v);
                const float fade=pitch*1.86f;
                const float rim=band(radius-.437f,.084f,.094f+fade);
                const float filling=m.trait<-.23f ? .14f : .79f;
                const float hole=1.f-ramp(.189f-fade,.279f+fade,radius);
                q.duct=std::max(q.duct,k*rim);
                q.bore=std::max(q.bore,k*filling*hole);
                break;
            }
            case Check: {
                const float displaced=v+.194f*m.trait*along+.079f*variation+.044f*fibre;
                const float aperture=(.118f+.147f*k+.047f*tiny)*(.42f+.58f*along);
                const float line=band(displaced,aperture,.062f+pitch*.57f);
                const float rim=band(std::abs(displaced)-aperture-.102f,.071f,.072f+pitch*.51f);
                q.split=std::max(q.split,k*taper*line);
                q.lip=std::max(q.lip,k*taper*rim);
                break;
            }
            case Break: {
                const float cross=std::abs(v+.11f*variation);
                const float edge=.78f*std::abs(u)+.65f*cross+.26f*u*m.trait*v;
                const float ragged=edge+.21f*fibre+.074f*tiny;
                const float defect=(1.f-ramp(.29f,.734f,ragged))*ramp(0.f,.22f,1.f-v*v);
                q.splinter=std::max(q.splinter,k*defect*taper);
                q.lip=std::max(q.lip,k*taper*band(ragged-.671f,.064f,.097f)*ramp(0.f,.39f,1.f-v*v));
                break;
            }
            case Crush:
            case Skid: {
                const float p=u*u+v*v+.34f*variation+.21f*fibre;
                const float rub=k*(1.f-ramp(.16f,1.17f,p))*taper*ramp(0.f,.44f,1.f-v*v);
                if (m.kind==Crush) q.bruise=std::max(q.bruise,rub);
                else q.rub=std::max(q.rub,rub);
                break;
            }
            case Scrape:
                q.scratch=std::max(q.scratch,k*taper*band(v+.14f*variation+.09f*tiny,
                                         .075f+.081f*along,.064f+pitch*1.07f));
                break;
            }
        });
    }

    // Only the test reader can remove a constituent. The production press
    // has no runtime selector and always uses the complete section.
    friend struct EndwoodWitness;
    enum class Remove { Nothing, Growth, Rays, Canals, Damage, Pitch, Rub };
    struct Reading {
        Signal surface;
        float exposed, radius, directionX, directionY;
        Wood wood;
    };
    Reading inspect(float xMm,float yMm,Remove omit) const {
        using namespace bench;
        if (!std::isfinite(xMm) || !std::isfinite(yMm) ||
            std::abs(xMm)>320000.f || std::abs(yMm)>320000.f)
            throw std::invalid_argument("Endwood address outside chart");
        const float x=cycle(xMm,span), y=cycle(yMm,span);
        const float bowing=bow(x,y), bend=crook(x,y);
        const float pale=response(x+3.9f*bend,y-4.11f*bowing);
        const float w=burr(x+.53f*bowing,y+.45f*bend);
        const float chip=splinter(x+.37f*w,y-.36f*pale);
        const float fine=fibres(x+.061f*chip,y+.074f*w);
        const float dust=fleck(x+.046f*fine,y-.038f*chip);
        const float polishField=polish(x+1.43f*pale,y+1.57f*w);
        const float rind=crazing(x+.17f*chip,y+.19f*w);
        const Axis a=axis(x+3.57f*bowing,y+3.16f*bend);
        const float radius=std::max(0.f,a.radius+(.481f*pale+.112f*w+.051f*chip)*
                                      ramp(0.f,6.f,a.radius));
        Wood q{};
        if (omit!=Remove::Growth) rings(q,a,radius,.67f*pale+.33f*w);
        details(q,x,y,fine,dust,chip);
        if (omit==Remove::Rays) q.ray=0;
        if (omit==Remove::Canals) q.duct=q.bore=0;
        if (omit==Remove::Damage) q.split=q.lip=q.splinter=0;
        if (omit==Remove::Rub) q.bruise=q.rub=q.scratch=0;

        const float under=unit(.27f+.84f*q.late+.27f*q.density+.21f*chip);
        const float canal=q.bore*under, outline=q.duct*(.38f+under*.62f);
        const float loss=unit(q.split+.91f*q.splinter+.31f*q.scratch);
        const float pressure=unit(.86f*q.bruise+.79f*q.rub);
        const float fibresOut=unit(.76f*q.lip+.53f*q.splinter);
        const float nearCore=1.f-ramp(.34f,2.59f,radius);
        const float sap=ramp(trunk.sap-trunk.sapWidth,trunk.sap+trunk.sapWidth,
                             radius+6.1f*bowing+2.39f*pale);
        const float tissue=.031f*fine+.026f*dust+.029f*chip;
        const float face=.057f*bowing+.047f*bend+.037f*pale+.027f*w;
        // The dense latewood is slightly proud after the softer spring
        // growth wears back. A crushed patch levels it, breaking highlights.
        const float ridge=(1.f-.67f*pressure)*(.78f*q.density+.22f*q.late);
        const float open=unit(.46f-.45f*q.late+.21f*chip-.30f*fine-.28f*dust);
        float pigment=.537f+face+.071f*(sap-.5f)-.136f*nearCore+
                      (.043f*q.tone-.203f*q.density)+tissue+.163f*q.ray+
                      .137f*outline-.198f*canal-.051f*open-.052f*pressure+
                      .142f*fibresOut-.38f*loss;
        float relief=.485f+recipe.relief*(.81f*face+.126f*ridge-.076f*open+
                     .030f*q.ray+.013f*q.tone+.026f*fine+.014f*dust+.017f*chip)-
                     .122f*canal-.083f*pressure+.057f*q.lip-.394f*loss;
        float scatter=.54f+.055f*pale-.123f*ridge+.14f*open+.071f*chip+
                      .046f*fine+.029f*dust+.197f*canal-.176f*pressure+
                      .093f*q.ray+.232f*loss+.076f*q.lip;
        float exposed=1.f;
        if (sealed && omit!=Remove::Pitch) {
            // Old pitch remains in earlywood, pores and closed checks.
            // Broken edges and the tops of compressed ridges expose wood.
            // A torn pocket can have a matte perimeter and smooth centre.
            const float scuff=.83f*q.rub+.61f*q.bruise+.97f*q.scratch;
            const float contact=unit(.429f+.317f*polishField+.17f*pale+.156f*w+
                                      .14f*chip+.121f*rind+.076f*fine+.068f*dust);
            const float deposit=recipe.bias+.22f*open+.39f*canal+.14f*q.split;
            const float rubbed=contact+.47f*ridge+.23f*q.lip+.34f*q.splinter+scuff-deposit;
            exposed=ramp(.19f,.478f,rubbed);
            const float ragged=4.f*exposed*(1.f-exposed);
            const float smooth=unit(.39f+.54f*pressure+.24f*polishField-.27f*rind);
            const float pitchPigment=.286f+.061f*bowing+.044f*pale+.028f*w+.039f*chip+
                                      .027f*fine-.036f*q.density-.169f*loss+.034f*q.lip;
            const float pitchRelief=.561f+.042f*pale+.029f*w+.034f*rind+.019f*fine+
                                     .036f*ridge-.20f*loss-.054f*pressure;
            const float pitchRoughness=.397f-.211f*smooth+.069f*w+.053f*rind+
                                        .061f*fine+.167f*loss+.029f*open;
            pigment=mix(pitchPigment,pigment+.092f-.044f*open,exposed)+.043f*ragged;
            relief=mix(pitchRelief,relief-.062f,exposed)+.017f*ragged;
            scatter=mix(pitchRoughness,scatter,exposed)+.102f*ragged;
        }
        return {{unit(pigment),unit(relief),unit(scatter)},exposed,radius,a.dx,a.dy,q};
    }

public:
    Endwood(const Spec& spec,unsigned slot)
        : recipe(timber(spec,slot)),pitch(spec.pitchMmX),
          sealed(recipe.fabric==street::Fabric::PitchWood),
          bow(spec,0x7017u,recipe.spacing*2.46f,recipe.spacing*2.71f),
          crook(spec,0xa215u,recipe.spacing*3.14f,recipe.spacing*1.94f),
          response(spec,0x53f1u,recipe.spacing*.83f,recipe.spacing*.58f),
          burr(spec,0x6129u,recipe.inclusion*1.36f,recipe.inclusion*.97f),
          splinter(spec,0x8147u,.96f,1.14f),
          fibres(spec,0xb961u,recipe.particle*1.96f,recipe.particle*2.17f),
          fleck(spec,0x70a3u,recipe.particle*1.19f,recipe.particle*1.28f),
          polish(spec,0xa421u,recipe.spacing*.29f,recipe.spacing*.36f),
          crazing(spec,0x86b5u,recipe.particle*3.31f,recipe.particle*3.86f),
          marks(spec) {
        Run stem(spec.seed^0x86b717cbu);
        Run tools(spec.seed^0x496b7101u);
        grow(stem);
        cut(tools);
    }
    Signal sample(float xMm,float yMm) const {
        return inspect(xMm,yMm,Remove::Nothing).surface;
    }
};
} // namespace orra::section
