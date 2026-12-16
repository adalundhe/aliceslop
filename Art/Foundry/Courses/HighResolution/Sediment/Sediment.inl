// Two dry deposits seen in their own 32 cm chart. Irregular sheets and
// driftlets are physical cuts inside the stock. Anatomy of the road, wheel
// passage, material occupancy and current flow are assigned outside this book.
class Sediment {
    enum Form : unsigned { Peel, Fragment, Drift, Grain };
    bench::Bed sites;
    bench::Field thick,shift,web,crumb,tooth,powder;
    float pitch;
    bool clay;
public:
    Sediment( const Spec& s,const Recipe& r )
      : sites(s),thick(s,8102,r.spacing*1.11f,r.spacing*1.08f),
        shift(s,8194,r.spacing*.58f,r.spacing*.61f),
        web(s,8361,r.inclusion*3.72f,r.inclusion*4.19f),
        crumb(s,8375,r.inclusion*.73f,r.inclusion*.66f),
        tooth(s,8402,.34f,.37f),powder(s,8436,.153f,.165f),pitch(s.pitchMmX),clay(r.slot==14u) {
        if( r.fabric!=Fabric::Clay || (!clay && r.slot!=19u) ) throw std::invalid_argument("Unknown sediment");
        using namespace bench;
        Run run(s.seed^0xbc082da1u);
        const auto draw=[&](float low,float high) {return run.value(low,high);};
        const auto angle=[&]() {return draw(-3.1415926f,3.1415926f);};
        const auto stamp=[&](Form form,float x,float y,float a,float b,float theta,float strength) {
            sites.strike(form,x,y,a,b,theta,strength,draw(-1.f,1.f));
        };
        const int clusters=int((320.f*320.f)/(r.spacing*r.spacing)*(clay?1.06f:1.53f));
        for(int i=0;i<clusters;++i) {
            const float x=draw(0,320),y=draw(0,320),t=angle(),a=r.spacing*draw(.27f,.58f);
            const float l=std::cos(t),m=std::sin(t);
            const float amplitude=draw(.43f,.98f);
            if(clay) {
                const float b=a*draw(.53f,.91f);
                stamp(Peel,x,y,a,b,t,amplitude);
                // Smaller remnants cluster at the ragged side. Their
                // hinge follows the parent flake, with local tears.
                const int count=run.count(3,11);
                for(int j=0;j<count;++j) {
                    const float u=draw(-.83f,.83f)*a,v=draw(.58f,1.35f)*b;
                    const float e=r.inclusion*draw(.61f,2.81f);
                    const float f=e*draw(.29f,.95f),turn=t+draw(-.94f,.94f);
                    stamp(Fragment,x+l*u-m*v,y+m*u+l*v,e,f,turn,amplitude);
                }
            } else {
                // Each taper has one concave arm and a shallower bank.
                // Lobes overlap near their origins and part downstream.
                const float b=a*draw(.19f,.45f);
                const int count=run.count(1,4);
                for(int j=0;j<count;++j) {
                    const float u=draw(-.29f,.48f)*a, v=draw(-1.2f,1.2f)*b;
                    const float e=a*draw(.73f,1.41f),f=b*draw(.53f,1.1f),turn=t+draw(-.36f,.34f);
                    stamp(Drift,x+l*u-m*v,y+m*u+l*v,e,f,turn,amplitude);
                }
            }
        }
        // Sparse coarse accessory particles, some trapped in short groups.
        // They are a separate size class from the unresolved matrix.
        for(int i=0; i<(clay?410:1520); ++i) {
            const float x=draw(0,320), y=draw(0,320), t=angle();
            const int count=run.count(1,clay?3:6);
            for(int j=0;j<count;++j) {
                const float d=r.inclusion*draw(.44f,2.64f),theta=t+draw(-.95f,.95f);
                const float a=r.inclusion*draw(.13f,.55f), b=a*draw(.41f,.93f);
                stamp(Grain,x+d*std::cos(theta),y+d*std::sin(theta),a,b,theta,draw(.51f,1.f));
            }
        }
    }
    Signal sample( float x,float y ) const {
        using namespace bench;
        const float a=thick(x,y),b=shift(x,y);
        const float w=web(x+2.65f*a,y+1.89f*b);
        const float m=crumb(x+.39f*w,y+.54f*w);
        const float n=tooth(x,y),f=powder(x,y);
        float rise=0.f,lip=0.f,cut=0.f,dull=0.f,open=0.f,grit=0.f,pit=0.f;
        sites.visit(x,y,[&](const Mark& mark,float u,float v) {
            const float p=mark.strength,twist=mark.trait;
            const float local=pitch*std::sqrt(mark.vx*mark.vx+mark.vy*mark.vy);
            const float mask=1.f-ramp(.77f,.998f,std::max(std::abs(u),std::abs(v)));
            if(mark.kind==Grain) {
                const float edge=std::max(std::abs(u)+.19f*std::abs(v),.41f*std::abs(u)+std::abs(v));
                const float cover=(1.f-ramp(.47f-.21f*local,.83f,edge+.085f*n))*mask;
                const float value=p*cover*(1.f-ramp(.62f,1.75f,local));
                if(twist<-.38f)pit=std::max(pit,value);
                else grit=std::max(grit,value*(.79f+.23f*twist+.17f*u));
                return;
            }
            if(mark.kind==Drift) {
                // A curved spine, a blunt head, an asymmetrical pair of
                // shoulders and a taper. Coarse material gathers at one rim.
                const float bend=.57f*twist*(u*u-.31f)+.10f*w+.012f*m;
                const float d=(v-bend)/(.51f-.28f*u);
                const float head=ramp(-.94f,-.48f,u);
                const float tail=1.f-ramp(-.46f,1.f,u);
                const float flow=mask*head*tail*p;
                const float crest=flow*(1.f-ramp(.04f,1.17f,std::abs(d)));
                const float bank=flow*band(d-.55f,.142f,.124f+.23f*local);
                const float hollow=flow*band(d+.93f,.11f,.104f+.27f*local);
                rise=std::max(rise,crest);
                lip=std::max(lip,bank);
                cut=std::max(cut,hollow);
                dull=std::max(dull,crest*(.54f+.42f*twist));
                open=std::max(open,flow*ramp(.027f,.72f,d));
            } else {
                // Discontinuous sheared leaves. A lifted outer rim ends
                // in a split on only one part of the patch. No closed net.
                const float z=v+.24f*u*twist-.165f*u*u;
                const float a0=std::abs(u),b0=std::abs(z);
                const float shape=std::max({a0+.27f*b0,.37f*a0+b0,.71f*a0+.73f*b0});
                const float dist=.745f-shape+.115f*w+.046f*m+.033f*n;
                const float thickSide=ramp(-.63f,.62f,z+.66f*twist*u+.33f*w);
                const float depth=p*mask*ramp(-.037f,.082f+.33f*local,dist);
                const float lifted=mask*p*thickSide;
                const float edge=lifted*band(dist-.082f,.047f,.047f+.38f*local);
                const float nick=lifted*band(dist+.008f,.019f,.027f+.25f*local);
                const float tear=lifted*ramp(.012f,.49f,u+.28f*w)*ramp(.04f,.13f,dist)*
                    band(z-.27f+.15f*u+.094f*w+.017f*m,.018f,.028f+.31f*local);
                const float scar=std::max(nick,tear);
                rise=std::max(rise,depth*(.7f+.17f*u+.18f*twist));
                cut=std::max(cut,scar);
                lip=std::max(lip,edge);
                open=std::max(open,mark.kind==Fragment ? depth : 0.f);
                dull=std::max(dull,depth*(1.f-thickSide));
            }
        });
        const float pore=ramp(.39f,.72f,-.59f*n-.39f*m-.31f*f);
        const float sparse=grit*(clay ? .78f : .53f+.45f*open+.36f*lip);
        const float fines=.066f*n+.073f*f+.073f*m;
        if(clay) {
            const float pigments=.408f+.087f*a+.077f*b+.058f*w+.088f*rise+
                .236f*lip-.331f*cut-.158f*dull+.132f*open+.36f*sparse-.29f*pit+.74f*fines;
            const float relief=.389f+.064f*a+.073f*b+.04f*w+.264f*rise+
                .212f*lip-.21f*cut+.104f*open+.129f*sparse-.19f*pit-.091f*pore+.34f*fines;
            const float scatter=.61f+.078f*w+.087f*m+.057f*n-.28f*dull-.165f*rise+
                .185f*cut+.13f*open-.27f*sparse+.124f*pore;
            return {unit(pigments),unit(relief),unit(scatter)};
        }
        const float sorted=rise*(.18f+.84f*dull);
        const float pigments=.413f+.11f*a+.076f*b+.069f*w+fines+
            .17f*rise-.215f*sorted+.167f*lip-.187f*cut+.427f*sparse-.226f*pit;
        const float relief=.373f+.080f*a+.056f*b+.044f*w+.44f*fines+
            .282f*rise+.075f*lip-.071f*cut+.213f*sparse-.169f*pit-.05f*pore;
        const float scatter=.71f+.049f*b+.081f*m+.061f*n+.074f*f+
            .082f*cut-.191f*sorted-.115f*lip-.286f*sparse+.19f*pit;
        return {unit(pigments),unit(relief),unit(scatter)};
    }
};
