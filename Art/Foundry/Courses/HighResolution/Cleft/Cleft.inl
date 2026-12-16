// Inside orra::section::street. This is the riven face in plan. Bedding
// seen on a sawn edge is not a train of complete seams on that face.
struct Parting {
    unsigned slot;
    Fabric family;
    unsigned sheets, spurs, pockets;
    float lift, separation, iron, coal, white, crush, worn, strength;
};
inline constexpr Parting splitData[] = {
    // Dark lithic sandstone, isolated clay/coal chips, detrital mica.
    {3u,Fabric::Bedding, 15, 3, 121, .109f,.55f,.71f,1.00f,.87f,.58f,.53f,.94f},
    // Lighter quartz-rich ground, mottled fines, limonite pocks.
    {4u,Fabric::Bedding,  7, 2,  83, .079f,.41f,1.0f,.34f,.51f,.38f,.69f,.81f},
    // A split flag, rough broken skin above planar exposed benches.
    {5u,Fabric::Shale,   29, 5,  58, .223f,.79f,.32f,.49f,.39f,.75f,.34f,.88f},
};
inline const Parting& parting( const Recipe& r ) {
    for ( const auto& p:splitData )
        if ( p.slot==r.slot && p.family==r.fabric ) return p;
    throw std::invalid_argument("Missing riven surface specification");
}
struct Trace {
    float pit{}, terrace{}, shoulder{}, recess{}, toe{}, crack{};
    float oxide{}, carbon{}, plate{}, mica{}, crushed{};
};
class Cleft {
    using Noise = bench::Field;
    enum Form : unsigned { Bench, Scale, Burr, Film, Fleck, Lens, Slit };
    const Parting m;
    const float pitch, fleck, fine, season;
    Noise ground, stain, oxide, chip, grit, minute, sand, patch, rust;
    bench::Bed sheets;

    // Local failure follows a few inclined parting planes. Each ends at a
    // differently directed step. No neighbour shares a permanent fracture.
    void split( const Spec& s, const Recipe& r ) {
        using namespace bench;
        Run dice(s.seed^0x710d64c1u);
        auto range=[&](float a,float b){return dice.value(a,b);};
        auto pos=[&](){return range(0.f,320.f);};
        auto spin=[&](){return range(-3.141593f,3.141593f);};
        const float joint=spin();
        const float flank=joint+range(.62f,1.25f);
        const float d=r.spacing, k=r.inclusion;
        for ( unsigned i=0; i<m.sheets; ++i ) {
            const float x=pos(),y=pos(),a=d*range(.46f,1.32f);
            const float b=a*range(.37f,.96f);
            const float angle=(i%3==1?flank:(i%3==2?spin():joint))+range(-.62f,.62f);
            const float t=range(-1.f,1.f), loss=range(.43f,.99f);
            const float ex=std::cos(angle),ey=std::sin(angle);
            sheets.strike(Bench,x,y,a,b,angle,loss,t);
            const int n=dice.count(2,int(m.spurs)+1);
            for ( int j=0; j<n; ++j ) {
                const float u=range(-.58f,.57f),v=.61f-.38f*std::abs(u)+range(-.22f,.20f);
                const float h=x+a*ex*u-b*ey*v,l=y+a*ey*u+b*ex*v;
                const float rot=angle+range(-.64f,.81f);
                const float extent=a*range(.13f,.48f);
                const float breadth=extent*range(.23f,.68f);
                const float force=loss*range(.43f,.92f), drift=range(-1.f,1.f);
                sheets.strike(Scale,h,l,extent,breadth,rot,force,drift);
                if ( j==0 || range(0,1)<.22f ) {
                    const float skew=range(.62f,1.73f)*(t<0?-1.f:1.f);
                    const float run=extent*range(.65f,1.29f), gap=range(.27f,.89f);
                    sheets.strike(Slit,h,l,run,gap,rot+skew,loss,range(-1.f,1.f));
                }
                if ( j==1 ) {
                    const float gap=k*range(.11f,.26f), tilt=angle+range(-.83f,.57f);
                    sheets.strike(Burr,h,l,extent*.53f,gap,tilt,loss,range(-1.f,1.f));
                }
            }
        }
        // Small clots and detached tabular grains occur in pockets. A few
        // dark carbonaceous chips remain partly covered by a worn rind.
        for ( unsigned j=0; j<m.pockets; ++j ) {
            const float x=pos(),y=pos(),angle=spin(),v=range(-1.f,1.f);
            const float a=k*range(.36f,1.22f),b=a*range(.35f,.92f);
            const float inside=range(.37f,1.f);
            sheets.strike(Lens,x,y,a,b,angle,inside,v);
            const int count=dice.count(3,12);
            for ( int i=0; i<count; ++i ) {
                const float r0=range(.27f,2.46f)*a, turn=spin();
                const float xx=x+r0*std::cos(turn),yy=y+r0*std::sin(turn);
                const float chipSize=range(.19f,.77f)*std::min(k,2.4f);
                const float gap=chipSize*range(.30f,.81f), tilt=angle+range(-1.37f,1.57f);
                sheets.strike(i%3?Fleck:Film,xx,yy,chipSize,gap,tilt,range(.42f,1.f),v);
            }
        }
    }

    Trace breaks( float x,float y,float cloud,float rough,float speckle,float fines ) const {
        using namespace bench;
        Trace out;
        sheets.visit(x,y,[&](const Mark& mark,float u,float v) {
            const float a=std::abs(u), b=std::abs(v), k=mark.trait;
            const float reach=1.f-ramp(.72f,1.f,std::max(a,b));
            const float strength=mark.strength*reach;
            const float width=pitch*std::sqrt(mark.vx*mark.vx+mark.vy*mark.vy);
            const float blur=std::max(.012f,.52f*width);
            const float edge=.078f*cloud+.059f*rough+.051f*speckle+.021f*fines;
            if ( mark.kind==Bench || mark.kind==Scale ) {
                // A tapering face on the low side of a broken, often
                // dovetailed lip. The back of the scar feathers into stone.
                const float bevel=.25f*std::max(0.f,u-.08f)-.176f*std::min(.0f,u+.13f);
                const float front=v+.20f*k*u+.65f*bevel+.091f*std::abs(u+k)+edge-.56f;
                const float limit=std::max(.99f*a+.38f*b+.18f*u*v*k,
                                             .63f*a-.89f*v-.13f*k*u);
                const float side=1.f-ramp(.43f,.91f,limit+.061f*rough+.039f*speckle);
                const float visible=strength*side;
                const float face=(1.f-ramp(-blur,blur,front))*visible;
                const float flat=mark.kind==Bench?.88f+.17f*u-.19f*v:.71f+.28f*u-.11f*v;
                const float ridge=visible*band(front-.036f,.027f,blur+.017f);
                const float under=visible*band(front+.061f,.036f,blur+.024f);
                const float row=unit(.49f+.68f*cloud+.37f*speckle+.18f*k);
                out.terrace=std::max(out.terrace,face*flat);
                out.shoulder=std::max(out.shoulder,ridge*row);
                out.recess=std::max(out.recess,under*(.78f-.42f*row));
                out.toe=std::max(out.toe,visible*band(front+.25f,.25f,.21f));
                out.plate=std::max(out.plate,face*(.65f-.23f*k));
                return;
            }
            const float taper=1.f-ramp(.61f,1.98f,width);
            const float strength0=strength*taper;
            if ( mark.kind==Slit || mark.kind==Burr ) {
                const float line=v+.61f*rough+.25f*speckle+.15f*fines+
                                  .41f*k*std::abs(u-.31f)-.23f*k;
                const float gap=band(line,.25f,blur+.12f)*strength0*unit(.75f-.48f*u);
                if ( mark.kind==Slit ) out.crack=std::max(out.crack,gap);
                else out.mica=std::max(out.mica,gap);
                return;
            }
            const bool core=mark.kind==Lens;
            const float d=std::max(a+.32f*b+.19f*k*v,b+.49f*a-.23f*k*u)+
                          (.109f*speckle+.077f*fines+.157f*rough);
            const float lump=strength0*(1.f-ramp(.47f-blur,.69f+blur,d));
            const float halo=strength*(1.f-ramp(.13f,.92f,d));
            if ( mark.kind==Film ) out.mica=std::max(out.mica,lump);
            else if ( k<-.31f ) out.carbon=std::max(out.carbon,lump);
            else if ( k>.07f ) out.oxide=std::max(out.oxide,.51f*lump+.49f*halo);
            else out.pit=std::max(out.pit,lump);
            if (core) out.crushed=std::max(out.crushed,halo*(.76f+.19f*k));
        });
        return out;
    }
public:
    Cleft( const Spec& s,const Recipe& r )
        : m(parting(r)),pitch(s.pitchMmX),fleck(r.inclusion),
          fine(bench::ramp(.66f,1.96f,r.particle/pitch)),
          season(bench::fraction(s.seed^0xba5d183bu)-.5f),
          ground(s,6257,1.29f*r.spacing,1.13f*r.spacing),
          stain(s,6263,.76f*r.spacing,.82f*r.spacing),
          oxide(s,6271,2.15f*r.inclusion,2.34f*r.inclusion),
          chip(s,6277,.82f*r.inclusion,.76f*r.inclusion),
          grit(s,6287,.29f*r.inclusion,.27f*r.inclusion),
          minute(s,6299,.73f*r.particle,.86f*r.particle),
          sand(s,6301,1.39f*r.particle,1.36f*r.particle),
          patch(s,6311,.31f*r.spacing,.34f*r.spacing),
          rust(s,6317,.61f*r.inclusion,.64f*r.inclusion),sheets(s) {
        split(s,r);
    }

    Signal sample( float x,float y,const Recipe& r,const Fragments& cover,
                   const Fragments& grains,const bench::Bed& marks ) const {
        using namespace bench;
        auto wrap=[](float a){return cycle(a,320.f);};
        const float a=ground(x,y);
        const float b=stain(x+.18f*r.spacing*a,y+.17f*r.spacing*a);
        const float wash=patch(x+fleck*(1.37f*b-.26f*a),y+fleck*(.74f*a-.38f*b));
        const float patina=oxide(x+1.25f*fleck*wash,y+1.33f*fleck*b);
        const float clast=chip(x+fleck*(.27f*patina+.17f*a),y-.34f*fleck*wash);
        const float cut=grit(x+.19f*fleck*clast,y+.117f*fleck*patina);
        const float mineral=rust(x-.37f*fleck*cut,y+.41f*fleck*clast);
        const float grain=sand(x+.22f*fleck*cut,y+.17f*fleck*clast);
        const float silt=minute(x+.36f*r.particle*grain,y+.33f*r.particle*cut);
        const auto spall=breaks(x,y,wash,clast,cut,silt);
        const auto tool=scribed(marks,x,y,pitch,cut,mineral,grain,patina);
        const auto gravel=cover.at(wrap(x+fleck*(.45f*wash+.13f*cut)),
                                   wrap(y+fleck*(.39f*patina+.14f*clast)),.42f,.72f);
        const auto shard=grains.at(wrap(x+r.particle*(.56f*cut+.21f*grain)),
                                   wrap(y+r.particle*(.51f*clast+.20f*silt)),.27f,.62f);
        const float packet=ramp(.04f,.79f,.53f*wash+.43f*patina+.35f*b+.22f*cut);
        const float pocket=ramp(.037f,.61f,-.57f*b-.49f*wash+.26f*patina-.19f*mineral);
        const float pearl=shard.face*fine*(shard.tone-.5f);
        const float open=ramp(.17f,.82f,.57f*grain+.46f*cut+.38f*mineral);
        const float face=gravel.face*(.29f+.71f*open);
        const float coal=m.coal*unit(spall.carbon+.67f*tool.ghost+
                                    face*(1.f-ramp(.018f,.16f,gravel.tone))*(.46f+.61f*pocket));
        const float brown=m.iron*unit(spall.oxide+.65f*packet*face*ramp(.30f,.79f,gravel.tone)+
                                      .28f*ramp(.17f,.78f,clast+.59f*mineral)*packet);
        const float mica=m.white*unit(spall.mica+.81f*tool.pin+
                                      fine*shard.face*ramp(.81f,.97f,shard.tone)*open);
        const float light=unit(.72f*tool.clast+face*ramp(.67f,.97f,gravel.tone)*
                               (.36f+.64f*packet)+.36f*ramp(.57f,.85f,grain+.39f*silt));
        const float pluck=m.crush*unit(.92f*spall.pit+.37f*tool.ghost+.79f*spall.crushed+
                                      .36f*ramp(.52f,.97f,-grain-.51f*cut-.39f*silt));
        const float nick=unit(.91f*tool.spall+.64f*tool.pick+.53f*tool.flaw+.66f*spall.crack);
        const float lip=spall.shoulder-.76f*spall.recess;
        const float rub=unit(m.worn*(.69f+.46f*a-.42f*wash+.51f*spall.plate)+.54f*tool.rub);
        const float bare=unit(1.f-.57f*rub-.12f*spall.terrace);
        const float floor=m.lift*(.23f*spall.plate-.99f*spall.terrace+.57f*lip+
                                  .32f*spall.toe+.16f*wash);
        const float groundTone=.081f*a+.072f*b+.055f*wash+.05f*patina;
        const float body=.066f*clast+.061f*cut+.034f*mineral;
        const float fineTone=.093f*grain+.061f*silt+.22f*pearl;
        // The colour ramp and all physical ranges belong to the original
        // material. Local crest colour never stands in for directional light.
        const float tint=.463f+.047f*season+m.strength*(groundTone+body+
                         fineTone*(.74f+.34f*bare)+.215f*light-.26f*coal+.21f*mica-
                         .152f*brown-.112f*pluck-.17f*nick-.083f*spall.crack)+
                         .052f*spall.plate-.031f*packet+.03f*tool.step;
        const float z=.513f+r.relief*(floor+.25f*body+.062f*wash+.033f*patina+
                       (.31f+.47f*bare)*fineTone+.09f*light-.071f*coal-.107f*pluck-
                       .31f*nick-.22f*spall.crack+.066f*tool.step)+
                       m.separation*(.039f*lip-.11f*spall.pit);
        const float rough=.44f+r.bias+.094f*cut+.075f*silt+.098f*grain-
                           .24f*rub-.157f*mica-.103f*light+.143f*pluck+.139f*coal+
                           .211f*nick+.089f*spall.recess+.108f*spall.crack-.11f*spall.plate;
        return {unit(tint),unit(z),unit(rough)};
    }
};
