// A dry 320 mm stock for the exposed sand bed. The enclosing layer owns the
// seam, charge and wheel location. Scar orientation within a single fleck is
// an immutable property of its cut. No sky, shadow or current wetness here.
class Infill {
    enum Grain : unsigned { Wash, Shard, Pepper, Skim, Splinter };
    const Recipe r;
    const float pitch;
    bench::Bed sites;
    bench::Field patch, seat, clod, powder, grit, tooth;
    Fragments chips, grains;
    struct Cut {
        float roll{}, split{}, ridge{}, white{}, rust{}, black{}, hollow{};
        float veil{}, taper{}, skirt{}, trap{}, shell{};
    };

    void pile( const Spec& s ) {
        using namespace bench;
        Run run(s.seed^0xc2b573a1u);
        const auto pick=[&](float a,float b){return run.value(a,b);};
        const auto centre=[&](){return pick(0.f,s.widthMm);};
        const auto angle=[&](){return pick(-3.14159265f,3.14159265f);};
        const auto form=[&](Grain kind,float x,float y,float a,float b,float t) {
            const float strength=pick(.47f,.99f);
            const float trait=pick(-1.f,1.f);
            sites.strike(kind,x,y,a,b,t,strength,trait);
        };
        const float d=r.spacing, g=r.inclusion, f=r.particle;
        const int beds=int(s.widthMm*s.heightMm/(d*d));
        for(int i=0;i<beds;++i) {
            const float x=centre(),y=centre(),t=angle();
            const float u=std::cos(t),v=std::sin(t);
            const float length=d*pick(.29f,.81f), width=g*pick(.78f,2.41f);
            // An incomplete run of compact facets, narrowing into the
            // powder. Small plucked pieces gather on one lip. There is no
            // continuous axis or implicit width of a paving joint.
            form(Skim,x,y,length,width,t);
            const int n=run.count(3,10);
            const float side=pick(-1.f,1.f)<0.f?-1.f:1.f;
            for(int j=0;j<n;++j) {
                const float along=length*pick(-1.34f,.89f);
                const float cross=width*pick(.42f,1.69f)*side;
                const float size=g*pick(.23f,1.23f), b=size*pick(.39f,.97f);
                const float a=t+pick(-1.f,1.f);
                form(j%3?Shard:Wash,x+u*along-v*cross,y+v*along+u*cross,size,b,a);
            }
            const int specks=run.count(5,18);
            for(int j=0;j<specks;++j) {
                const float along=length*pick(-.81f,1.12f);
                const float cross=-width*pick(.36f,1.30f)*side;
                const float a=f*pick(.35f,2.08f), b=a*pick(.27f,.76f);
                const float tilt=t+pick(-.82f,.57f);
                form(j%5?Pepper:Splinter,x+u*along-v*cross,y+v*along+u*cross,a,b,tilt);
            }
        }
        // Interlocked chips in small pockets. The central fragment can
        // be rounded gravel or a flat cleaved spall. Its companions follow
        // one broken edge before vanishing into the surrounding matrix.
        for(int i=0;i<beds*3;++i) {
            const float x=centre(),y=centre(),t=angle();
            const float u=std::cos(t),v=std::sin(t);
            const float a=g*pick(.58f,1.98f), b=a*pick(.43f,.96f);
            form(i%4?Shard:Wash,x,y,a,b,t);
            const int count=run.count(2,8);
            for(int j=0;j<count;++j) {
                const float along=pick(-1.21f,1.35f)*a, cross=pick(.63f,1.91f)*b;
                const float e=g*pick(.21f,.70f), h=e*pick(.31f,.92f);
                const float turn=t+pick(-1.36f,1.27f);
                form(j%4?Splinter:Pepper,x+u*along-v*cross,y+v*along+u*cross,e,h,turn);
            }
        }
    }
    Cut fragments(float x,float y,float a,float b,float c) const {
        using namespace bench;
        Cut z{};
        sites.visit(x,y,[&](const Mark& m,float u,float v) {
            const float trait=m.trait;
            const float scale=pitch*std::sqrt(m.vx*m.vx+m.vy*m.vy);
            const float strength=m.strength*(1.f-ramp(.82f,1.03f,scale));
            const float taper=1.f-ramp(.83f,.998f,std::max(std::abs(u),std::abs(v)));
            const float w=strength*taper;
            if(m.kind==Skim) {
                // A compact tongue can end in two tips. Only one shoulder
                // is piled, the opposite edge tapers into darker loose dust.
                const float k=.55f-.26f*u;
                const float edge=(v+.34f*trait*(u*u-.36f)+.118f*b+.035f*c)/k;
                const float mass=w*ramp(-.91f,-.35f,u)*(1.f-ramp(.24f,1.f,u));
                const float nick=.79f*ramp(.11f,.68f,u)*band(edge+.22f+.21f*a,.081f,.17f+scale);
                z.taper=std::max(z.taper,mass*(1.f-nick)*(1.f-ramp(.46f,1.12f,std::abs(edge))));
                z.skirt=std::max(z.skirt,mass*band(edge-.73f,.132f,.17f+.41f*scale));
                z.veil=std::max(z.veil,mass*band(edge+.85f,.24f,.48f+.51f*scale));
                return;
            }
            const float p=std::abs(u+.22f*trait*v), q=std::abs(v-.116f*u);
            const float warp=.043f*a+.039f*b+.027f*c;
            const float shape=m.kind==Wash ? std::sqrt(u*u+v*v) :
                std::max({p+.13f*q,q+.24f*p,.72f*p+.64f*q,.88f*u+.63f*v-.11f});
            const float dist=.807f-shape+warp;
            const float fill=w*ramp(-.035f,.108f+.43f*scale,dist);
            if(m.kind==Pepper) {
                z.black=std::max(z.black,fill);
                z.trap=std::max(z.trap,fill*(.64f+.20f*trait));
                return;
            }
            const float cap=unit(.864f+.178f*trait*u+.16f*v-.23f*std::abs(v+trait*.29f*u));
            const float room=w*ramp(-.035f,.243f+.39f*scale,dist);
            const float body=room*(m.kind==Wash ? 1.f-.48f*shape*shape : cap);
            const float lip=fill*band(dist-.128f,.058f,.074f+.48f*scale);
            const float rift=fill*band(v+.18f*u+.34f*trait+.038f*a,.039f,.05f+.45f*scale);
            const float cleft=rift*ramp(.063f,.47f,u)*ramp(.12f,.53f,-trait);
            z.roll=std::max(z.roll,body);
            z.ridge=std::max(z.ridge,lip*(.51f+.39f*trait));
            z.split=std::max(z.split,cleft);
            z.hollow=std::max(z.hollow,w*band(dist+.038f,.062f,.09f+.49f*scale));
            if(trait<-.56f) z.rust=std::max(z.rust,fill);
            else if(trait>.13f || m.kind==Splinter) {
                z.white=std::max(z.white,fill*(.85f+.15f*a));
                z.shell=std::max(z.shell,room*cap);
            }
        });
        return z;
    }
public:
    Infill(const Spec& s,const Recipe& stock)
      : r(registration(s,stock.slot)),pitch(s.pitchMmX),sites(s),
        patch(s,9302,r.spacing*1.46f,r.spacing*1.29f),seat(s,9312,.48f*r.spacing,.57f*r.spacing),
        clod(s,9360,1.17f*r.inclusion,1.29f*r.inclusion),
        powder(s,9373,.64f*r.inclusion,.63f*r.inclusion),
        grit(s,9398,.93f*r.particle,.89f*r.particle),tooth(s,9413,.38f*r.particle,.41f*r.particle),
        chips(r.inclusion,pitch,s.seed^0xc32ab0f1u),grains(r.particle,pitch,s.seed^0x8395c4d1u) {
        if(r.slot!=17u || r.fabric!=Fabric::Granular ||
           stock.fabric!=r.fabric || stock.spacing!=r.spacing || stock.inclusion!=r.inclusion ||
           stock.particle!=r.particle || stock.depth!=r.depth || stock.relief!=r.relief ||
           stock.bias!=r.bias || stock.tools!=r.tools || stock.pore!=r.pore ||
           !(r.spacing>r.inclusion &&
           r.inclusion>r.particle && r.particle>0.f))
            throw std::invalid_argument("Unregistered bedding cut");
        pile(s);
    }
    Signal sample(float x,float y) const {
        using namespace bench;
        const float h=patch(x,y),k=seat(x,y),w=clod(x+.8f*h,y+.65f*k);
        const float a=powder(x+.34f*w,y+.18f*k);
        const float b=grit(x+.14f*w,y+.07f*a),c=tooth(x+.031f*b,y+.054f*a);
        const auto z=fragments(x,y,w,a,b);
        const auto coarse=chips.at(x+.53f*k+.133f*b,y+.36f*h+.095f*a,.16f,.91f);
        const auto fine=grains.at(x+.064f*a+.043f*b,y+.092f*w+.031f*b,.21f,.78f);
        const float white=ramp(.48f,.89f,coarse.tone)*coarse.face;
        const float stone=(coarse.tone-.46f)*coarse.face;
        const float sand=(fine.tone-.5f)*fine.face;
        const float gap=1.f-ramp(.012f,.58f,.77f*coarse.core+.24f*fine.core+.74f*z.roll);
        const float comp=unit(.41f+.56f*h+.43f*k+.24f*w+.53f*z.taper);
        const float crowd=unit(.44f-.52f*k+.29f*a+.6f*z.skirt);
        const float packed=unit(.78f*z.taper+.27f*comp);
        const float contact=unit(z.roll+.56f*z.ridge+.46f*z.white);
        const float open=(1.f-.77f*packed)*(1.f-.73f*contact);
        const float ground=.082f*a+.078f*b+.075f*c+.236f*sand;
        const float pock=ramp(.33f,.72f,-.65f*b-.43f*c-.19f*w)*gap;
        const float dark=unit(.71f*z.black+.52f*z.veil+.76f*pock+.25f*z.hollow);
        const float pigment=.431f+.127f*h+.129f*k+.098f*w+
            open*(ground+.392f*stone+.18f*white-.053f*gap)+.37f*z.white+
            .189f*z.roll+.131f*z.ridge+.128f*z.skirt-.34f*z.rust-.257f*z.split-
            .351f*dark-.131f*z.taper+.059f*crowd;
        // Keep tall relief on the gravel shoulders. The individual sand
        // grains are usually embedded, leaving only their crowns exposed.
        const float height=.43f+.061f*h+.052f*k+.038f*w+.021f*a+
            open*(.024f*b+.017f*c+.041f*fine.core+.075f*coarse.core+
                  .036f*coarse.slope*coarse.face-.034f*gap)+
            .246f*z.roll+.069f*z.ridge-.164f*z.split-.056f*z.hollow+
            .067f*z.skirt-.088f*z.taper-.067f*z.trap-.057f*pock;
        const float scatter=.671f+.103f*a+.085f*b+.056f*c-.116f*k-
            .214f*comp+.144f*crowd+.149f*dark+.113f*gap-.279f*z.shell-
            .17f*z.roll-.208f*z.taper+.116f*z.split-.167f*white;
        return {unit(pigment),unit(height),unit(scatter)};
    }
};
