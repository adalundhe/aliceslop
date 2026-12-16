#pragma once
#include "Stone.hpp"

// A 320 mm contact face in millimetres. This does not know the enclosing sett,
// its border or its pose. Some crystal faces run over the repeat. The owner of
// a missing corner, exposed bed or joint remains the physical course.
namespace orra::section {
class Scarp {
    friend struct ScarpWitness;
    enum class Omit { None, Spar, Flakes, Pluck, Spall, Split, Rub };
    enum Cut : unsigned { Feldspar, Biotite, Chip, Break };
    using Field=bench::Field;
    using Bed=bench::Bed;
    using Run=bench::Run;
    const street::Recipe grade;
    const float pitch;
    Field stock, enclave, quartz, sand, tooth, mass, dust;
    street::Fragments gritstone, powder;
    Bed crystals, flake, damage;

    static street::Recipe checked(const Spec& s,unsigned slot) {
        const auto r=street::registration(s,slot);
        if (!owns(slot) || r.fabric!=street::Fabric::Granite)
            throw std::invalid_argument("Unissued granite face");
        return r;
    }

    // Each group inherits a local habit, including the direction of its
    // cleavage. Sparse coarse tablets interlock with finer crystals. The
    // remainder exposes a fractured quartz-rich groundmass. All dimensions
    // and abundance choices here are authored, not geological measurements.
    void intergrowth(const Spec& s) {
        Run run(s.seed^0x2ec4b869u);
        const float d=s.inclusionMm, c=s.toothMm;
        auto value=[&](float l,float h) { return run.value(l,h); };
        constexpr float pi=3.14159265359f;
        for (int i=0;i<2450;++i) {
            const float x=value(0,320), y=value(0,320), theta=value(-pi,pi);
            const float group=value(.65f,1.32f);
            const float tint=value(-.86f,.83f);
            const int n=run.count(3,10);
            for (int j=0;j<n;++j) {
                const float xx=x+d*value(-2.67f,2.67f), yy=y+d*value(-2.67f,2.67f);
                const float longHalf=d*group*value(.216f,.856f);
                const float shortHalf=longHalf*value(.38f,.95f);
                const float angle=theta+value(-.51f,.51f);
                const float colour=.59f*tint+value(-.4f,.4f);
                const float aspect=value(-1,1);
                crystals.strike(Feldspar,xx,yy,longHalf,shortHalf,angle,colour,aspect);
                if (j==1 && aspect>.25f) {
                    // Narrow, near-parallel remnant beside the first parting.
                    const float shift=shortHalf*value(.86f,1.25f);
                    crystals.strike(Feldspar,xx-shift*std::sin(angle),yy+shift*std::cos(angle),
                                    .78f*longHalf,.48f*shortHalf,angle+.049f,-.6f*colour,-aspect);
                }
            }
        }
        // Mica books and fines tend to travel together. Vary density between
        // enclaves instead of choosing a black or white dot for every grain.
        for (int i=0;i<2740;++i) {
            const float x=value(0,320), y=value(0,320);
            const float theta=value(-pi,pi), group=value(.48f,1.36f);
            const float scale=enclave(x,y);
            const int n=run.count(1,6)+int(7.f*bench::ramp(-.16f,.62f,scale));
            for (int j=0;j<n;++j) {
                const float u=value(-.84f,.84f)*d, v=value(-.58f,.58f)*d;
                const float xx=x+u*std::cos(theta)-v*std::sin(theta);
                const float yy=y+u*std::sin(theta)+v*std::cos(theta);
                const float a=c*group*value(.19f,.95f), b=a*value(.47f,.93f);
                const float angle=theta+value(-1.48f,1.48f), lift=value(-1,1), split=value(-1,1);
                flake.strike(Biotite,xx,yy,a,b,angle,lift,split);
            }
        }
    }

    // Piecewise fissures, never a closed outline or a full-length cut.
    // One side carries a staggered shoulder. Some stop in a chip and some
    // fork. A segment spans its real endpoints plus an antialiasing apron.
    void split(Run& run,float x,float y,float dir,float width,int count,bool fork) {
        const float bearing=dir;
        for (int n=0;n<count;++n) {
            const float progress=float(n)/float(count);
            dir=bench::mix(dir,bearing,.27f)+run.value(-.48f,.48f);
            const float length=grade.inclusion*run.value(.64f,1.94f);
            const float dx=length*std::cos(dir), dy=length*std::sin(dir);
            const float radius=width*(1.f-.8f*progress);
            const float strength=run.value(.56f,.96f)*(1.f-.47f*progress);
            damage.strike(Break,x+dx*.5f,y+dy*.5f,.5f*length+.36f,
                          radius+.52f,dir,strength,radius);
            x+=dx;
            y+=dy;
            if (fork && n==count/3) {
                const float angle=dir+(run.count(0,1)?-.84f:.84f);
                split(run,x,y,angle,.71f*radius,run.count(2,4),false);
            }
        }
    }

    void weather(const Spec& s) {
        Run run(s.seed^0x5d2034c9u);
        // Groups of broken facets, including independent small scars. A
        // reduced relief on the detached face retains the parent minerals.
        for (int i=0;i<148;++i) {
            const float x=run.value(0,320), y=run.value(0,320);
            const float dir=run.value(-3.14f,3.14f);
            const float a=i<44 ? s.spacingMm*run.value(.145f,.438f)
                               : s.inclusionMm*run.value(.68f,1.94f);
            const float b=a*run.value(.28f,.82f), strength=run.value(.41f,.98f);
            const float lean=run.value(-1,1);
            damage.strike(Chip,x,y,a,b,dir,strength,lean);
            const int count=run.count(2,6);
            for (int j=0;j<count;++j) {
                const float u=a*run.value(-.94f,.94f);
                const float v=(j%2?1.f:-1.f)*b*run.value(.58f,1.33f);
                const float r=a*run.value(.113f,.58f);
                const float h=r*run.value(.28f,.75f);
                const float angle=dir+run.value(-.74f,.74f);
                const float depth=strength*run.value(.46f,1.07f);
                damage.strike(Chip,x+u*std::cos(dir)-v*std::sin(dir),y+u*std::sin(dir)+v*std::cos(dir),
                              r,h,angle,depth,run.value(-1,1));
            }
            if (i<40 || i%6==1) {
                const float width=run.value(.115f,.316f);
                split(run,x+.6f*a*std::cos(dir),y+.6f*a*std::sin(dir),dir,
                      width,run.count(4,11),i%3!=0);
            }
        }
    }

    // Signed inward distance in chart millimetres. Trim opposite corners on
    // unlike planes. Keep enough margin that the final antialiasing apron
    // dies before the spatial mark's rectangular search bounds.
    static float edge(float u,float v,float a,float b,float t,float nick) {
        const float h=std::min(a,b);
        const float flat=std::min((.90f-std::abs(u))*a,(.88f-std::abs(v))*b);
        const float cut=std::min(1.24f+.21f*t-std::abs(u+.88f*v+.1f*t),
                                 1.35f-.17f*t-std::abs(.91f*u-v+.09f*t));
        return std::min(flat,std::min(cut*.78f*h,flat+.082f*h)+nick);
    }
    struct Hit {
        float d=-10.f, light=0.f, rise=0.f, rough=0.f, part=0.f;
    };

    Signal read(float xMm,float yMm,Omit omit) const {
        using namespace bench;
        if (!std::isfinite(xMm) || !std::isfinite(yMm) ||
            std::abs(xMm)>320000.f || std::abs(yMm)>320000.f)
            throw std::invalid_argument("Street chart outside address space");
        const float x=cycle(xMm,320.f), y=cycle(yMm,320.f);
        const float region=stock(x,y);
        const float banding=enclave(x+2.17f*region,y-2.64f*region);
        const float q=quartz(x+1.1f*banding,y+.91f*region);
        const float coarse=sand(x+.55f*q,y+.65f*banding);
        const float grit=tooth(x+.23f*coarse,y-.25f*q);
        // The broad, milky patches run through several mineral groups.
        // Smaller broken edges encroach on the larger plates. Accessory
        // fragments affect matrix tone, not an independent overlay.
        const float veil=mass(x+7.25f*banding+3.87f*q,y-5.76f*region+3.43f*coarse);
        const float clast=dust(x+.21f*coarse-.72f*q,y+.61f*region+.84f*banding);
        const auto chips=gritstone.at(cycle(x+.57f*q+.37f*coarse,320.f),
                                      cycle(y+.71f*banding+.31f*grit,320.f),.24f,.96f);
        const auto splinters=powder.at(cycle(x+.28f*coarse+.07f*grit,320.f),
                                       cycle(y+.36f*q-.15f*coarse,320.f),.61f,.89f);
        const float shard=chips.face*(chips.tone-.5f);
        const float shardlet=splinters.face*(splinters.tone-.5f)*
                             ramp(.43f,1.95f,.302f/pitch);
        const float variegation=.76f*shard+.82f*shardlet;
        const float ripple=.094f*grit+.076f*coarse+.092f*variegation;
        const float fine=.65f*coarse+.78f*grit+.59f*variegation;
        const float aa=.78f*pitch;
        const float xx=cycle(x+.29f*q+.133f*fine-.104f*clast,320.f);
        const float yy=cycle(y+.24f*coarse+.21f*q+.063f*grit,320.f);
        Hit first, second;
        if (omit!=Omit::Spar) crystals.visit(xx,yy,[&](const Mark& m,float u,float v) {
            const float a=1.f/std::sqrt(m.ux*m.ux+m.uy*m.uy);
            const float b=1.f/std::sqrt(m.vx*m.vx+m.vy*m.vy);
            const float t=m.trait;
            const float limit=std::min(a*(1.f-std::abs(u)),b*(1.f-std::abs(v)))-aa;
            const float d=std::min(limit,edge(u,v,a,b,t,ripple));
            if (d<=-aa) return;
            // Signed depth decides which tablet interrupts the other. Keep a
            // second hit to filter the boundary rather than drawing a rim.
            const float line=(v-.28f*t+.064f*u)*b;
            const float cleavage=band(line,.062f+.018f*t,aa)*
                                  ramp(-.85f,-.43f,u)*band(u-.045f,.53f,.29f);
            const float twin=(ramp(-aa,aa,line)-.5f)*(.063f+.062f*t);
            const Hit h {d, .566f+.201f*m.strength+twin+.059f*fine,
                         .032f*m.strength+.044f*t*u+.13f*twin,
                         -.067f+.18f*t+.24f*twin,cleavage};
            if (h.d>first.d) {second=first;first=h;}
            else if (h.d>second.d) second=h;
        });
        const float clarity=unit(.72f+.34f*q+.12f*grit+.213f*clast+.21f*variegation);
        const float spar=ramp(-aa,aa,first.d)*(.38f+.62f*clarity);
        const float overlap=ramp(-aa,0.f,second.d);
        const float weight=1.f-.5f*overlap*(1.f-ramp(0.f,1.17f*aa,first.d-second.d));
        const float cleavage=spar*mix(second.part,first.part,weight);
        const float boundary=spar*(1.f-ramp(0.f,.183f+aa,std::abs(first.d)))+
                               .51f*spar*overlap*(1.f-ramp(0.f,.12f+aa,first.d-second.d));
        float mica=0, lifted=0, leaf=0;
        if (omit!=Omit::Flakes) flake.visit(xx,yy,[&](const Mark& m,float u,float v) {
            const float a=1.f/std::sqrt(m.ux*m.ux+m.uy*m.uy);
            const float b=1.f/std::sqrt(m.vx*m.vx+m.vy*m.vy);
            // Short books split into islands with almost equant and
            // angular ends. Matrix invades them unevenly. Do not mirror a
            // catalogue fleck at random angles across the entire chart.
            const float notch=.13f*grit+.103f*shard+.078f*q+.069f*coarse;
            const float d=edge(u,v,a,b,m.trait,notch);
            const float contact=unit(.82f-.29f*coarse+.19f*clast-.29f*variegation);
            const float broken=ramp(-.47f,-.04f,grit+.68f*shard+.52f*m.trait-.23f*u);
            const float mask=ramp(-aa,aa,d)*ramp(.0f,aa,.995f*b*(1.f-std::abs(v)))*
                             ramp(.0f,aa,.995f*a*(1.f-std::abs(u)))*contact*(.42f+.58f*broken);
            if (mask<=mica) return;
            mica=mask;
            const float seam=(v+.12f*u-.23f*m.trait)*b;
            leaf=(ramp(-aa,aa,seam)-.5f)*.113f+.076f*m.trait+.051f*variegation;
            lifted=ramp(.04f,.8f,m.strength+.28f*q-.15f*banding);
        });
        const float pit=omit==Omit::Pluck?0.f:unit(mica*lifted+
            boundary*ramp(.21f,.73f,-fine+.27f*banding)+.29f*cleavage*ramp(.24f,.72f,-q));
        const float rub=omit==Omit::Rub?0.f:ramp(-.17f,.74f,.69f*region-.46f*banding+.16f*q);
        const float smoky=.405f+.112f*q+.067f*fine-.061f*clast;
        const float shade=mix(smoky,mix(second.light,first.light,weight),spar);
        const float grain=mix(.053f*coarse,mix(second.rise,first.rise,weight),spar);
        const float finish=mix(.069f*q-.027f,mix(second.rough,first.rough,weight),spar);
        const float wear=(.084f*region+.062f*banding+.031f*q+.02f*grit);
        const float matrix=.133f*veil+.106f*region+.067f*banding;
        const float fleck=shard*(.205f+.09f*clast)+.242f*shardlet;
        const float torn=ramp(.26f,.76f,-fine+.32f*shardlet)*(.2f+.8f*boundary);
        float pigment=mix(shade+matrix,.108f+leaf+.061f*fine+.32f*matrix,mica)+
                      fleck+.058f*grit-.093f*torn;
        float depth=.556f+wear+mix(grain,.21f*leaf-.047f,mica)*(1.f-.62f*rub)+
                    .034f*variegation-.039f*torn;
        float rough=.424f+grade.bias+mix(finish,-.11f-.41f*leaf,mica)+.096f*fine-.196f*rub+
                    .085f*shardlet-.082f*clast+.107f*torn;
        pigment-=.067f*cleavage+.053f*pit+.028f*rub;
        depth-=(.212f*pit+.048f*cleavage+.021f*boundary)*(1.f-.53f*rub);
        rough+=.251f*pit+.078f*cleavage+.057f*boundary;

        float scar=0, terrace=0, crack=0, lip=0;
        damage.visit(x,y,[&](const Mark& m,float u,float v) {
            const float a=1.f/std::sqrt(m.ux*m.ux+m.uy*m.uy);
            const float b=1.f/std::sqrt(m.vx*m.vx+m.vy*m.vy);
            if (m.kind==Break && omit!=Omit::Split) {
                const float fade=ramp(0.f,.34f,(1.f-std::abs(u))*a);
                const float across=b*v+(.119f*q+.086f*coarse+.042f*grit)*fade;
                const float width=m.trait*(.89f+.26f*coarse+.28f*boundary);
                const float active=m.strength*fade*ramp(0.f,aa,(1.f-std::abs(v))*b);
                crack=std::max(crack,active*band(across,width,aa)*ramp(0.f,aa,width));
                lip=std::max(lip,active*band(across-.12f,width+.095f,aa));
            }
            if (m.kind==Chip && omit!=Omit::Spall) {
                const float d=edge(u,v,a,b,m.trait,.36f*q+.19f*coarse+.10f*fine);
                const float fade=ramp(0.f,aa,(1.f-std::abs(u))*a)*ramp(0.f,aa,(1.f-std::abs(v))*b);
                const float face=m.strength*ramp(-aa,aa,d)*fade;
                const float step=ramp(-aa,aa,(v+.44f*u+.12f*m.trait)*b+ripple);
                scar=std::max(scar,face*(.72f+.17f*m.trait*u+.24f*step));
                terrace=std::max(terrace,face*(1.f-ramp(.11f,.59f,d)));
            }
        });
        // Fresh relief can be both lower AND paler. No painted shadow,
        // wetness, lighting, opacity or soil is stored in the three axes.
        pigment+=scar*(.153f+.062f*fine-.063f*q)-.115f*crack+.042f*terrace;
        depth-=.318f*scar+.216f*crack+.053f*lip+.046f*terrace;
        rough+=.236f*scar+.145f*crack+.07f*lip+.086f*terrace;
        return {unit(pigment),unit(depth),unit(rough)};
    }

public:
    static constexpr bool owns(unsigned slot) { return slot==2u; }
    Scarp(const Spec& s,unsigned slot)
        : grade(checked(s,slot)), pitch(s.pitchMmX),
          stock(s,47081,grade.spacing*1.31f,grade.spacing*1.07f),
          enclave(s,47251,grade.spacing*.38f,grade.spacing*.54f),
          quartz(s,47393,grade.inclusion*.87f,grade.inclusion*.98f),
          sand(s,47407,grade.particle*.82f,grade.particle*.73f),
          tooth(s,47491,grade.particle*.184f,grade.particle*.197f),
          mass(s,47629,grade.spacing*1.87f,grade.spacing*2.11f),
          dust(s,47639,grade.inclusion*.66f,grade.inclusion*.43f),
          gritstone(grade.particle*.84f,pitch,s.seed^0xe315109fu),
          powder(grade.particle*.31f,pitch,s.seed^0xb9ed4367u),
          crystals(s), flake(s), damage(s) {
        intergrowth(s);
        weather(s);
    }
    Signal sample(float xMm,float yMm) const { return read(xMm,yMm,Omit::None); }
};
} // namespace orra::section
